#include "language_adapter.hpp"
#include "unified_ast_backend_impl.hpp"
#include "semantic_types.hpp"
#include "node_config.hpp"
#include "jsx_name_extraction.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"
#include "duckdb/common/helper.hpp"
#include <cstring>

// Tree-sitter language declarations
extern "C" {
const TSLanguage *tree_sitter_typescript();
}

namespace duckdb {

//==============================================================================
// TypeScript Adapter implementation
//==============================================================================

// Included twice (#215): once with DEF_TYPE live for the named rules, once with
// DEF_TYPE_ANON live for the anonymous tokens that share their type string.
// See LanguageAdapter::GetAnonNodeConfigs() and ruby_types.def.
#define DEF_TYPE(raw_type, semantic_type, name_strat, native_strat, flags)                                             \
	{raw_type, NodeConfig(SemanticTypes::semantic_type, ExtractionStrategy::name_strat,                                \
	                      NativeExtractionStrategy::native_strat, flags)},
#define DEF_TYPE_ANON(raw_type, semantic_type, name_strat, native_strat, flags)

const unordered_map<string, NodeConfig> TypeScriptAdapter::node_configs = {
// TypeScript-specific type definitions (includes JavaScript as base)
#include "../typescript/typescript_types.def"
};

#undef DEF_TYPE
#undef DEF_TYPE_ANON

#define DEF_TYPE(raw_type, semantic_type, name_strat, native_strat, flags)
#define DEF_TYPE_ANON(raw_type, semantic_type, name_strat, native_strat, flags)                                        \
	{raw_type, NodeConfig(SemanticTypes::semantic_type, ExtractionStrategy::name_strat,                                \
	                      NativeExtractionStrategy::native_strat, flags)},

const unordered_map<string, NodeConfig> TypeScriptAdapter::node_configs_anon = {
#include "../typescript/typescript_types.def"
};

#undef DEF_TYPE
#undef DEF_TYPE_ANON

string TypeScriptAdapter::GetLanguageName() const {
	return "typescript";
}

vector<string> TypeScriptAdapter::GetAliases() const {
	return {"typescript", "ts"};
}

void TypeScriptAdapter::InitializeParser() const {
	parser_wrapper_ = make_uniq<TSParserWrapper>();
	auto ts_language = tree_sitter_typescript();
	parser_wrapper_->SetLanguage(ts_language, "TypeScript");
}

unique_ptr<TSParserWrapper> TypeScriptAdapter::CreateFreshParser() const {
	auto fresh_parser = make_uniq<TSParserWrapper>();
	auto ts_language = tree_sitter_typescript();
	fresh_parser->SetLanguage(ts_language, "TypeScript");
	return fresh_parser;
}

string TypeScriptAdapter::GetNormalizedType(const string &node_type) const {
	const NodeConfig *config = GetNodeConfig(node_type);
	if (config) {
		return SemanticTypes::GetSemanticTypeName(config->semantic_type);
	}
	return node_type; // Fallback to raw type
}

string TypeScriptAdapter::ExtractNodeName(TSNode node, const string &content) const {
	const char *node_type_str = ts_node_type(node);
	const NodeConfig *config = GetNodeConfig(node_type_str);

	if (config) {
		// Import statements: extract string_fragment (without quotes) from string child
		if (strcmp(node_type_str, "import_statement") == 0 || strcmp(node_type_str, "import_require_clause") == 0) {
			TSNode string_node = FindChildByTypeNode(node, "string");
			if (!ts_node_is_null(string_node)) {
				string result = FindChildByType(string_node, content, "string_fragment");
				if (!result.empty()) {
					return result;
				}
				return ExtractNodeText(string_node, content);
			}
			return "";
		}
		// JSX names come from one shared helper, because .jsx takes
		// JavaScriptAdapter::ExtractNodeName and .tsx takes TypeScriptAdapter's.
		// The two classes are siblings and share nothing, and an unhandled CUSTOM
		// strategy returns "" with no error. See jsx_name_extraction.hpp.
		if (config->name_strategy == ExtractionStrategy::CUSTOM && strncmp(node_type_str, "jsx_", 4) == 0) {
			return ExtractJSXName(node, content);
		}
		// #460. `declare module "m" { }` is named by the module's string, without
		// its quotes; `declare namespace N { }` by its identifier. The `name`
		// field sits on the wrapped module / internal_module child.
		if (config->name_strategy == ExtractionStrategy::CUSTOM && strcmp(node_type_str, "ambient_declaration") == 0) {
			uint32_t named_count = ts_node_named_child_count(node);
			for (uint32_t i = 0; i < named_count; i++) {
				TSNode child = ts_node_named_child(node, i);
				const char *child_type = ts_node_type(child);
				if (strcmp(child_type, "module") != 0 && strcmp(child_type, "internal_module") != 0) {
					continue;
				}
				TSNode name_node = ts_node_child_by_field_name(child, "name", 4);
				if (ts_node_is_null(name_node)) {
					return "";
				}
				if (strcmp(ts_node_type(name_node), "string") == 0) {
					string fragment = FindChildByType(name_node, content, "string_fragment");
					return fragment.empty() ? ExtractNodeText(name_node, content) : fragment;
				}
				return ExtractNodeText(name_node, content);
			}
			return "";
		}
		return ExtractByStrategy(node, content, config->name_strategy);
	}

	// TypeScript-specific fallbacks
	string node_type = string(node_type_str);
	if (node_type.find("declaration") != string::npos) {
		return FindChildByType(node, content, "identifier");
	}

	return "";
}

string TypeScriptAdapter::ExtractNodeValue(TSNode node, const string &content) const {
	const char *node_type_str = ts_node_type(node);
	const NodeConfig *config = GetNodeConfig(node_type_str);

	if (config) {
		// Note: value_strategy is now repurposed as native_strategy for pattern-based extraction
		// For backward compatibility, we'll return empty string since most nodes don't need legacy value extraction
		return "";
	}

	return "";
}

bool TypeScriptAdapter::IsPublicNode(TSNode node, const string &content) const {
	const char *node_type_str = ts_node_type(node);
	string node_type = string(node_type_str);

	// Check if node or parent is an export statement
	if (node_type.find("export") != string::npos) {
		return true;
	}
	TSNode parent = ts_node_parent(node);
	if (!ts_node_is_null(parent)) {
		string parent_type = string(ts_node_type(parent));
		if (parent_type.find("export") != string::npos) {
			return true;
		}
	}

	// Check child nodes for accessibility modifiers
	uint32_t child_count = ts_node_child_count(node);
	for (uint32_t i = 0; i < child_count; i++) {
		TSNode child = ts_node_child(node, i);
		const char *child_type = ts_node_type(child);
		if (strcmp(child_type, "accessibility_modifier") == 0) {
			string mod_text = ExtractNodeText(child, content);
			return mod_text == "public";
		}
	}

	return false;
}

const unordered_map<string, NodeConfig> &TypeScriptAdapter::GetNodeConfigs() const {
	return node_configs;
}

const unordered_map<string, NodeConfig> &TypeScriptAdapter::GetAnonNodeConfigs() const {
	return node_configs_anon;
}

ParsingFunction TypeScriptAdapter::GetParsingFunction() const {
	// Return a lambda that captures the templated parsing function
	return [](const void *adapter, const string &content, const string &language, const string &file_path,
	          int32_t peek_size, const string &peek_mode) -> ASTResult {
		auto typed_adapter = static_cast<const TypeScriptAdapter *>(adapter);
		return UnifiedASTBackend::ParseToASTResultTemplated(typed_adapter, content, language, file_path, peek_size,
		                                                    peek_mode);
	};
}

} // namespace duckdb
