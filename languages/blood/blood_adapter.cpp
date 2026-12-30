#include "language_adapter.hpp"
#include "unified_ast_backend_impl.hpp"
#include "semantic_types.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"
#include "duckdb/common/helper.hpp"
#include <cstring>

// Tree-sitter language declarations
extern "C" {
const TSLanguage *tree_sitter_blood();
}

namespace duckdb {

//==============================================================================
// Blood Adapter implementation
// Effect-typed systems language: items declare the services they need and the
// errors they fail with, and carry requires/ensures contracts.
//==============================================================================

#define DEF_TYPE(raw_type, semantic_type, name_strat, native_strat, flags)                                             \
	{raw_type, NodeConfig(SemanticTypes::semantic_type, ExtractionStrategy::name_strat,                                \
	                      NativeExtractionStrategy::native_strat, flags)},

const unordered_map<string, NodeConfig> BloodAdapter::node_configs = {
#include "../blood/blood_types.def"
};

#undef DEF_TYPE

string BloodAdapter::GetLanguageName() const {
	return "blood";
}

vector<string> BloodAdapter::GetAliases() const {
	return {"blood"};
}

void BloodAdapter::InitializeParser() const {
	parser_wrapper_ = make_uniq<TSParserWrapper>();
	auto ts_language = tree_sitter_blood();
	parser_wrapper_->SetLanguage(ts_language, "Blood");
}

unique_ptr<TSParserWrapper> BloodAdapter::CreateFreshParser() const {
	auto fresh_parser = make_uniq<TSParserWrapper>();
	auto ts_language = tree_sitter_blood();
	fresh_parser->SetLanguage(ts_language, "Blood");
	return fresh_parser;
}

string BloodAdapter::GetNormalizedType(const string &node_type) const {
	const NodeConfig *config = GetNodeConfig(node_type);
	if (config) {
		return SemanticTypes::GetSemanticTypeName(config->semantic_type);
	}
	return node_type; // Fallback to raw type
}

// Text of a node, guarded against a null node and a damaged byte range.
static string BloodNodeText(TSNode node, const string &content) {
	if (ts_node_is_null(node)) {
		return "";
	}
	uint32_t start = ts_node_start_byte(node);
	uint32_t end = ts_node_end_byte(node);
	if (end <= start || end > content.size()) {
		return "";
	}
	return content.substr(start, end - start);
}

// The name a path ends in: `std.tasks.all_n` gives `all_n`. A path node holds
// path_segment children; any other node gives its own text.
static string BloodLastSegment(TSNode node, const string &content) {
	if (ts_node_is_null(node)) {
		return "";
	}
	if (strcmp(ts_node_type(node), "path") == 0) {
		uint32_t count = ts_node_named_child_count(node);
		for (uint32_t i = count; i > 0; i--) {
			TSNode child = ts_node_named_child(node, i - 1);
			if (strcmp(ts_node_type(child), "path_segment") == 0) {
				return BloodNodeText(child, content);
			}
		}
	}
	return BloodNodeText(node, content);
}

// Name of the thing a call or access node reaches: the last path segment of
// the callee, or the `property` of a member access (`a.b.c(x)` gives `c`).
static string BloodCalleeName(TSNode node, const string &content, int depth) {
	if (ts_node_is_null(node) || depth > 8) {
		return "";
	}
	const char *type = ts_node_type(node);
	if (strcmp(type, "member_expr") == 0 || strcmp(type, "applied_member_expr") == 0) {
		return BloodNodeText(ts_node_child_by_field_name(node, "property", 8), content);
	}
	if (strcmp(type, "call_expr") == 0 || strcmp(type, "generic_call_expr") == 0 ||
	    strcmp(type, "call_block_expr") == 0) {
		return BloodCalleeName(ts_node_child_by_field_name(node, "function", 8), content, depth + 1);
	}
	if (strcmp(type, "applied_head") == 0 || strcmp(type, "question_expr") == 0) {
		return BloodCalleeName(ts_node_named_child(node, 0), content, depth + 1);
	}
	return BloodLastSegment(node, content);
}

// The text between the quotes of a `"..."` node, for `test "name" { }`.
static string BloodStringBody(TSNode node, const string &content) {
	if (ts_node_is_null(node)) {
		return "";
	}
	uint32_t count = ts_node_named_child_count(node);
	for (uint32_t i = 0; i < count; i++) {
		TSNode child = ts_node_named_child(node, i);
		if (strcmp(ts_node_type(child), "string_content") == 0) {
			return BloodNodeText(child, content);
		}
	}
	string text = BloodNodeText(node, content);
	if (text.size() >= 2 && text.front() == '"' && text.back() == '"') {
		return text.substr(1, text.size() - 2);
	}
	return text;
}

// First identifier in a binding pattern: `let (a, b) = ...` gives `a`.
static string BloodBindingName(TSNode node, const string &content, int depth) {
	if (ts_node_is_null(node) || depth > 6) {
		return "";
	}
	const char *type = ts_node_type(node);
	if (strcmp(type, "identifier") == 0 || strcmp(type, "raw_identifier") == 0) {
		return BloodNodeText(node, content);
	}
	if (strcmp(type, "path") == 0) {
		return BloodLastSegment(node, content);
	}
	uint32_t count = ts_node_named_child_count(node);
	for (uint32_t i = 0; i < count && i < 64; i++) {
		string name = BloodBindingName(ts_node_named_child(node, i), content, depth + 1);
		if (!name.empty()) {
			return name;
		}
	}
	return "";
}

string BloodAdapter::ExtractNodeName(TSNode node, const string &content) const {
	const char *node_type_str = ts_node_type(node);
	const NodeConfig *config = GetNodeConfig(node_type_str);
	if (!config) {
		return "";
	}
	if (config->name_strategy != ExtractionStrategy::CUSTOM) {
		return ExtractByStrategy(node, content, config->name_strategy);
	}

	string node_type = string(node_type_str);

	// Calls and accesses: the name of what is reached.
	if (node_type == "call_expr" || node_type == "generic_call_expr" || node_type == "call_block_expr" ||
	    node_type == "member_expr" || node_type == "applied_member_expr") {
		return BloodCalleeName(node, content, 0);
	}

	// `Type { field: v }` names the type; its field_initializer names the field.
	if (node_type == "construct_expr") {
		TSNode head = ts_node_named_child(node, 0);
		return BloodCalleeName(head, content, 0);
	}

	// `namespace a.b.c` has no name field and its path is a hidden rule, so the
	// name is the node's text after the keyword.
	if (node_type == "namespace_item") {
		string text = BloodNodeText(node, content);
		const string keyword = "namespace";
		if (text.compare(0, keyword.size(), keyword) == 0) {
			text = text.substr(keyword.size());
		}
		size_t first = text.find_first_not_of(" \t\r\n");
		size_t last = text.find_last_not_of(" \t\r\n;");
		return first == string::npos ? "" : text.substr(first, last - first + 1);
	}

	// `test "does a thing" { }`: the name is the string's text.
	if (node_type == "test_item") {
		return BloodStringBody(ts_node_child_by_field_name(node, "name", 4), content);
	}

	// `impl Trait for Type { }` is named for the type it extends.
	if (node_type == "impl_item") {
		return BloodNodeText(ts_node_child_by_field_name(node, "type", 4), content);
	}

	// `let` binds a pattern, which may destructure.
	if (node_type == "let_statement") {
		return BloodBindingName(ts_node_child_by_field_name(node, "pattern", 7), content, 0);
	}

	// `service Name<T> { }` and friends: the `name` field. A `type_parameter`
	// and a `dollar_hole` carry theirs the same way.
	TSNode name_node = ts_node_child_by_field_name(node, "name", 4);
	if (!ts_node_is_null(name_node)) {
		return BloodNodeText(name_node, content);
	}

	// An attribute `@name(args)` holds its name as a path child.
	if (node_type == "attribute") {
		uint32_t count = ts_node_named_child_count(node);
		for (uint32_t i = 0; i < count; i++) {
			TSNode child = ts_node_named_child(node, i);
			if (strcmp(ts_node_type(child), "path") == 0) {
				return BloodNodeText(child, content);
			}
		}
	}
	return "";
}

string BloodAdapter::ExtractNodeValue(TSNode node, const string &content) const {
	const char *node_type_str = ts_node_type(node);
	string node_type = string(node_type_str);

	// For literal types, extract the value
	if (node_type == "number" || node_type == "string" || node_type == "block_string" || node_type == "raw_string" ||
	    node_type == "bytes_string" || node_type == "c_string" || node_type == "char" || node_type == "boolean" ||
	    node_type == "unit") {
		uint32_t start = ts_node_start_byte(node);
		uint32_t end = ts_node_end_byte(node);
		return content.substr(start, end - start);
	}

	return "";
}

bool BloodAdapter::IsPublicNode(TSNode node, const string &content) const {
	// A Blood item is public when it carries a `visibility` child reading `pub`.
	// Members of a trait take the trait's visibility; this checks the node itself.
	uint32_t child_count = ts_node_named_child_count(node);
	for (uint32_t i = 0; i < child_count && i < 16; i++) {
		TSNode child = ts_node_named_child(node, i);
		if (strcmp(ts_node_type(child), "visibility") == 0) {
			return BloodNodeText(child, content) == "pub";
		}
	}
	return false;
}

const unordered_map<string, NodeConfig> &BloodAdapter::GetNodeConfigs() const {
	return node_configs;
}

ParsingFunction BloodAdapter::GetParsingFunction() const {
	return [](const void *adapter, const string &content, const string &language, const string &file_path,
	          int32_t peek_size, const string &peek_mode) -> ASTResult {
		auto typed_adapter = static_cast<const BloodAdapter *>(adapter);
		return UnifiedASTBackend::ParseToASTResultTemplated(typed_adapter, content, language, file_path, peek_size,
		                                                    peek_mode);
	};
}

} // namespace duckdb
