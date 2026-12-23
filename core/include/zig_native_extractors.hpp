#pragma once

#include "native_context_extraction.hpp"
#include <tree_sitter/api.h>

namespace duckdb {

//==============================================================================
// Zig-Specific Native Context Extractors
//==============================================================================
//
// WHY THIS FILE EXISTS (#322). zig_types.def declared `function_declaration`
// with native strategy NONE, and zig had no entry in NativeExtractionTraits, so
// no zig function ever reported a parameter. The `parameter` AST rows were
// present and correctly named; only the function's list was empty. This is the
// shape #220 fixed for lua: a capability with nothing behind it.
//
// GRAMMAR SHAPE (tree-sitter-zig node-types.json):
//
//     function_declaration   fields: name (identifier), type (return type), body
//       parameters           children: parameter*
//         parameter          fields: name (identifier), type
//
// So the extractor reads fields, not child positions. `comptime` before a
// parameter is an anonymous token and does not move either field.

// Forward declaration for ZigAdapter
class ZigAdapter;

// Base template for Zig extractors - default returns empty context
template <NativeExtractionStrategy Strategy>
struct ZigNativeExtractor {
	static NativeContext Extract(TSNode node, const string &content) {
		return NativeContext(); // Default: no extraction
	}
};

namespace zig_native_detail {

// Byte-range text, guarded against a null node and a damaged range.
inline string NodeText(TSNode node, const string &content) {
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

// Find the `parameters` child of a function_declaration. A function with no
// parameters still has an empty `parameters` node, and gives an empty list.
inline TSNode FindParametersNode(TSNode function_node) {
	uint32_t child_count = ts_node_child_count(function_node);
	for (uint32_t i = 0; i < child_count && i < 1000; i++) {
		TSNode child = ts_node_child(function_node, i);
		if (!ts_node_is_null(child) && strcmp(ts_node_type(child), "parameters") == 0) {
			return child;
		}
	}
	return TSNode {};
}

inline vector<ParameterInfo> ExtractParameters(TSNode function_node, const string &content) {
	vector<ParameterInfo> parameters;
	TSNode params_node = FindParametersNode(function_node);
	if (ts_node_is_null(params_node)) {
		return parameters;
	}
	uint32_t child_count = ts_node_child_count(params_node);
	for (uint32_t i = 0; i < child_count && i < 1000; i++) {
		TSNode child = ts_node_child(params_node, i);
		if (ts_node_is_null(child) || strcmp(ts_node_type(child), "parameter") != 0) {
			continue; // "(" "," ")" are punctuation
		}
		string name = NodeText(ts_node_child_by_field_name(child, "name", 4), content);
		string type = NodeText(ts_node_child_by_field_name(child, "type", 4), content);
		if (!name.empty()) {
			parameters.emplace_back(name, type);
		} else if (NodeText(child, content) == "...") {
			// #435: a varargs parameter is the anonymous token `...`, with no name or type field.
			parameters.emplace_back("...", "");
		}
	}
	return parameters;
}

} // namespace zig_native_detail

// `fn name(a: i32, b: []const u8) void { ... }`
template <>
struct ZigNativeExtractor<NativeExtractionStrategy::FUNCTION_WITH_PARAMS> {
	static NativeContext Extract(TSNode node, const string &content) {
		NativeContext context;
		try {
			context.parameters = zig_native_detail::ExtractParameters(node, content);
			context.signature_type = zig_native_detail::NodeText(ts_node_child_by_field_name(node, "type", 4), content);
		} catch (...) {
			context.signature_type = "";
			context.parameters.clear();
		}
		return context;
	}
};

} // namespace duckdb
