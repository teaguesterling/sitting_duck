#include "language_adapter.hpp"
#include "unified_ast_backend_impl.hpp"
#include "semantic_types.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"
#include "duckdb/common/helper.hpp"
#include <cstring>

// Tree-sitter language declarations
extern "C" {
const TSLanguage *tree_sitter_rust();
}

namespace duckdb {

//==============================================================================
// Rust Adapter implementation
//==============================================================================

// Included twice (#215): once with DEF_TYPE live for the named rules, once with
// DEF_TYPE_ANON live for the anonymous tokens that share their type string.
// See LanguageAdapter::GetAnonNodeConfigs() and ruby_types.def.
#define DEF_TYPE(raw_type, semantic_type, name_strat, native_strat, flags)                                             \
	{raw_type, NodeConfig(SemanticTypes::semantic_type, ExtractionStrategy::name_strat,                                \
	                      NativeExtractionStrategy::native_strat, flags)},
#define DEF_TYPE_ANON(raw_type, semantic_type, name_strat, native_strat, flags)

const unordered_map<string, NodeConfig> RustAdapter::node_configs = {
#include "../rust/rust_types.def"
};

#undef DEF_TYPE
#undef DEF_TYPE_ANON

#define DEF_TYPE(raw_type, semantic_type, name_strat, native_strat, flags)
#define DEF_TYPE_ANON(raw_type, semantic_type, name_strat, native_strat, flags)                                        \
	{raw_type, NodeConfig(SemanticTypes::semantic_type, ExtractionStrategy::name_strat,                                \
	                      NativeExtractionStrategy::native_strat, flags)},

const unordered_map<string, NodeConfig> RustAdapter::node_configs_anon = {
#include "../rust/rust_types.def"
};

#undef DEF_TYPE
#undef DEF_TYPE_ANON

string RustAdapter::GetLanguageName() const {
	return "rust";
}

vector<string> RustAdapter::GetAliases() const {
	return {"rust", "rs"};
}

void RustAdapter::InitializeParser() const {
	parser_wrapper_ = make_uniq<TSParserWrapper>();
	auto ts_language = tree_sitter_rust();
	parser_wrapper_->SetLanguage(ts_language, "Rust");
}

unique_ptr<TSParserWrapper> RustAdapter::CreateFreshParser() const {
	auto fresh_parser = make_uniq<TSParserWrapper>();
	auto ts_language = tree_sitter_rust();
	fresh_parser->SetLanguage(ts_language, "Rust");
	return fresh_parser;
}

string RustAdapter::GetNormalizedType(const string &node_type) const {
	const NodeConfig *config = GetNodeConfig(node_type);
	if (config) {
		return SemanticTypes::GetSemanticTypeName(config->semantic_type);
	}
	return node_type; // Fallback to raw type
}

string RustAdapter::ExtractNodeName(TSNode node, const string &content) const {
	const char *node_type_str = ts_node_type(node);
	const NodeConfig *config = GetNodeConfig(node_type_str);

	if (config && config->name_strategy != ExtractionStrategy::CUSTOM) {
		// Use declarations: extract the source module path
		if (strcmp(node_type_str, "use_declaration") == 0) {
			// scoped_use_list (use std::io::{Read, Write}):
			// source module is the scoped_identifier inside the list
			TSNode scoped_list = FindChildByTypeNode(node, "scoped_use_list");
			if (!ts_node_is_null(scoped_list)) {
				return FindChildByType(scoped_list, content, "scoped_identifier");
			}
			// Simple scoped path (use std::collections::HashMap):
			// source module is the inner scoped_identifier (path without leaf)
			TSNode outer = FindChildByTypeNode(node, "scoped_identifier");
			if (!ts_node_is_null(outer)) {
				TSNode inner = FindChildByTypeNode(outer, "scoped_identifier");
				if (!ts_node_is_null(inner)) {
					return ExtractNodeText(inner, content);
				}
				// 2-component path (use std::io): first child is the crate/module
				uint32_t child_count = ts_node_child_count(outer);
				for (uint32_t i = 0; i < child_count; i++) {
					TSNode child = ts_node_child(outer, i);
					const char *ctype = ts_node_type(child);
					if (strcmp(ctype, "identifier") == 0 || strcmp(ctype, "crate") == 0 ||
					    strcmp(ctype, "super") == 0 || strcmp(ctype, "self") == 0) {
						return ExtractNodeText(child, content);
					}
				}
				return ExtractNodeText(outer, content);
			}
			// Bare identifier or use_wildcard
			string name = FindChildByType(node, content, "identifier");
			if (name.empty()) {
				name = FindChildByType(node, content, "use_wildcard");
			}
			return name;
		}
		return ExtractByStrategy(node, content, config->name_strategy);
	}

	// Rust-specific fallbacks
	string node_type = string(node_type_str);
	if (node_type.find("function") != string::npos || node_type == "function_item") {
		return FindChildByType(node, content, "identifier");
	}
	if (node_type.find("struct") != string::npos || node_type == "struct_item") {
		return FindChildByType(node, content, "type_identifier");
	}
	if (node_type == "union_item") {
		// #460. `union U { .. }` names its type like a struct does. "union" is not
		// matched by the substring tests above, so it had no name.
		return FindChildByType(node, content, "type_identifier");
	}
	if (node_type.find("enum") != string::npos || node_type == "enum_item") {
		return FindChildByType(node, content, "type_identifier");
	}
	if (node_type.find("trait") != string::npos || node_type == "trait_item") {
		return FindChildByType(node, content, "type_identifier");
	}
	if (node_type.find("impl") != string::npos || node_type == "impl_item") {
		return FindChildByType(node, content, "type_identifier");
	}
	if (node_type.find("mod") != string::npos || node_type == "mod_item") {
		return FindChildByType(node, content, "identifier");
	}

	return "";
}

string RustAdapter::ExtractNodeValue(TSNode node, const string &content) const {
	const char *node_type_str = ts_node_type(node);
	const NodeConfig *config = GetNodeConfig(node_type_str);

	if (config) {
		// Note: value_strategy is now repurposed as native_strategy for pattern-based extraction
		// For backward compatibility, we'll return empty string since most nodes don't need legacy value extraction
		return "";
	}

	return "";
}

bool RustAdapter::IsPublicNode(TSNode node, const string &content) const {
	// Check for `pub` visibility modifier as a child node
	uint32_t child_count = ts_node_child_count(node);
	for (uint32_t i = 0; i < child_count; i++) {
		TSNode child = ts_node_child(node, i);
		const char *child_type = ts_node_type(child);
		if (strcmp(child_type, "visibility_modifier") == 0) {
			return true;
		}
	}
	return false;
}

const unordered_map<string, NodeConfig> &RustAdapter::GetNodeConfigs() const {
	return node_configs;
}

const unordered_map<string, NodeConfig> &RustAdapter::GetAnonNodeConfigs() const {
	return node_configs_anon;
}

ParsingFunction RustAdapter::GetParsingFunction() const {
	// Return a lambda that captures the templated parsing function
	return [](const void *adapter, const string &content, const string &language, const string &file_path,
	          int32_t peek_size, const string &peek_mode) -> ASTResult {
		auto typed_adapter = static_cast<const RustAdapter *>(adapter);
		return UnifiedASTBackend::ParseToASTResultTemplated(typed_adapter, content, language, file_path, peek_size,
		                                                    peek_mode);
	};
}

} // namespace duckdb
