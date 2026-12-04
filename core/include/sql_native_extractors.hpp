#pragma once

#include "native_context_extraction.hpp"
#include <tree_sitter/api.h>
#include <string>
#include <vector>
#include <set>
#include <map>

using namespace std;

namespace duckdb {

// Forward declaration
class SQLAdapter;

//==============================================================================
// SQL Native Context Extraction
//==============================================================================

template <NativeExtractionStrategy Strategy>
struct SQLNativeExtractor {
	static NativeContext Extract(TSNode node, const string &content) {
		return NativeContext();
	}
};

//==============================================================================
// SQL Function/Query Extraction (for CREATE statements, functions, views)
//==============================================================================

template <>
struct SQLNativeExtractor<NativeExtractionStrategy::FUNCTION_WITH_PARAMS> {
	static NativeContext Extract(TSNode node, const string &content) {
		NativeContext context;
		try {
			string node_type = ts_node_type(node);

			// #220: `create_function` is the node type that DECLARES
			// FUNCTION_WITH_PARAMS (sql_adapter.cpp:32), and it was the one node
			// type this dispatch did not handle. It fell through all twelve
			// branches into the generic else, which sets signature_type = "SQL"
			// and clears parameters -- so every CREATE FUNCTION reported zero
			// arguments while the declaration, the traits mapping and this
			// extractor were all present and correct for other node types.
			//
			// Scoped to the FUNCTION_WITH_PARAMS specialization: the identical
			// `create_table` dispatch also appears in CLASS_WITH_METHODS below,
			// and only this one is reached for create_function.
			if (node_type == "create_function") {
				context.signature_type = ExtractCreateFunctionReturnType(node, content);
				context.parameters = ExtractCreateFunctionArguments(node, content);
				context.modifiers = ExtractCreateFunctionModifiers(node, content);
			} else if (node_type == "create_table") {
				context.signature_type = "TABLE";
				context.parameters = ExtractTableColumns(node, content);
				context.modifiers = ExtractTableModifiers(node, content);
			} else if (node_type == "create_view") {
				context.signature_type = "VIEW";
				context.parameters = ExtractViewColumns(node, content);
				context.modifiers = ExtractViewModifiers(node, content);
			} else if (node_type == "invocation") {
				// tree-sitter-sql has no `function_call` node. A call is an
				// invocation: object_reference(name) "(" term "," term ")".
				context.signature_type = "FUNCTION";
				context.parameters = ExtractInvocationArguments(node, content);
				context.modifiers.clear();
			} else if (node_type == "window_function") {
				context.signature_type = "WINDOW_FUNCTION";
				context.parameters = ExtractWindowFunctionArgs(node, content);
				context.modifiers = ExtractWindowModifiers(node, content);
			} else if (node_type == "select_statement") {
				context.signature_type = DetermineSelectType(node, content);
				context.parameters = ExtractSelectParameters(node, content);
				context.modifiers = ExtractSelectModifiers(node, content);
			} else if (node_type == "insert_statement") {
				context.signature_type = "INSERT";
				context.parameters = ExtractInsertParameters(node, content);
				context.modifiers.clear();
			} else if (node_type == "update_statement") {
				context.signature_type = "UPDATE";
				context.parameters = ExtractUpdateParameters(node, content);
				context.modifiers.clear();
			} else if (node_type == "delete_statement") {
				context.signature_type = "DELETE";
				context.parameters = ExtractDeleteParameters(node, content);
				context.modifiers.clear();
			} else if (node_type == "statement") {
				context.signature_type = "STATEMENT";
				context.parameters.clear();
				context.modifiers.clear();
			} else if (node_type == "binary_expression") {
				context.signature_type = "BINARY_EXPR";
				context.parameters = ExtractBinaryExpressionOperands(node, content);
				context.modifiers = ExtractBinaryExpressionModifiers(node, content);
			} else if (node_type == "term") {
				context.signature_type = "TERM";
				context.parameters = ExtractTermComponents(node, content);
				context.modifiers.clear();
			} else if (node_type == "list") {
				context.signature_type = "LIST";
				context.parameters = ExtractListItems(node, content);
				context.modifiers.clear();
			} else {
				// Generic SQL construct
				context.signature_type = "SQL";
				context.parameters.clear();
				context.modifiers.clear();
			}
		} catch (...) {
			context.signature_type = "";
			context.parameters.clear();
			context.modifiers.clear();
		}
		return context;
	}

	// Public static methods for reuse by other specializations
	static vector<ParameterInfo> ExtractTableColumns(TSNode node, const string &content) {
		vector<ParameterInfo> columns;

		// Find column_definitions or column_definition nodes
		TSNode column_defs = {0};
		uint32_t child_count = ts_node_child_count(node);

		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type == "column_definitions" || child_type == "column_definition") {
				column_defs = child;
				break;
			}
		}

		if (ts_node_is_null(column_defs)) {
			return columns;
		}

		// Extract individual columns
		if (string(ts_node_type(column_defs)) == "column_definitions") {
			uint32_t col_count = ts_node_child_count(column_defs);
			for (uint32_t i = 0; i < col_count; i++) {
				TSNode col = ts_node_child(column_defs, i);
				if (string(ts_node_type(col)) == "column_definition") {
					ParameterInfo info = ExtractColumnInfo(col, content);
					if (!info.name.empty()) {
						columns.push_back(info);
					}
				}
			}
		} else {
			// Single column definition
			ParameterInfo info = ExtractColumnInfo(column_defs, content);
			if (!info.name.empty()) {
				columns.push_back(info);
			}
		}

		return columns;
	}

	static ParameterInfo ExtractColumnInfo(TSNode col_def, const string &content) {
		ParameterInfo info;
		info.is_optional = false;
		info.is_variadic = false;

		uint32_t child_count = ts_node_child_count(col_def);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(col_def, i);
			string child_type = ts_node_type(child);

			if (child_type == "identifier" || child_type == "column") {
				info.name = ExtractNodeText(child, content);
			} else if (child_type == "bigint" || child_type == "varchar" || child_type == "int" ||
			           child_type == "decimal" || child_type == "timestamp" || child_type.find("keyword_") == 0) {
				info.type = ExtractNodeText(child, content);
			}
		}

		return info;
	}

	static vector<ParameterInfo> ExtractViewColumns(TSNode node, const string &content) {
		vector<ParameterInfo> columns;

		// For views, we could extract the SELECT clause columns
		// This is a simplified implementation
		TSNode select_stmt = FindChildByType(node, "select_statement");
		if (!ts_node_is_null(select_stmt)) {
			// Extract columns from SELECT clause
			columns = ExtractSelectColumns(select_stmt, content);
		}

		return columns;
	}

	static vector<ParameterInfo> ExtractSelectColumns(TSNode select_stmt, const string &content) {
		vector<ParameterInfo> columns;

		// Find the select expression list
		TSNode select_expr = FindChildByType(select_stmt, "select_expression");
		if (!ts_node_is_null(select_expr)) {
			uint32_t child_count = ts_node_child_count(select_expr);
			for (uint32_t i = 0; i < child_count; i++) {
				TSNode child = ts_node_child(select_expr, i);
				string child_type = ts_node_type(child);

				if (child_type == "identifier" || child_type == "field") {
					ParameterInfo info;
					info.name = ExtractNodeText(child, content);
					info.type = ""; // SQL columns don't have explicit types in SELECT
					info.is_optional = false;
					info.is_variadic = false;
					columns.push_back(info);
				}
			}
		}

		return columns;
	}

	// CREATE FUNCTION f(name TYPE, ...) -- the DECLARATION form, where each
	// argument carries a name AND a type. Measured shape:
	//
	//     create_function
	//       keyword_create, keyword_function
	//       object_reference(get_user_name)
	//       function_arguments
	//         "(" function_argument "," function_argument ")"
	//       keyword_returns
	//       varchar                       <- the return type
	//       function_body
	//
	//     function_argument -> identifier(user_id), int(INTEGER)
	//
	// NOT the same as ExtractFunctionArguments below, which serves the CALL
	// site: there an argument is an expression with no declared type, which is
	// why that helper sets type = "" and comments "SQL function args don't have
	// explicit types". True of a call, false of a declaration -- reusing it here
	// would put "user_id INTEGER" in the NAME and leave the type empty.
	//
	// THE TYPE NODE'S OWN TYPE VARIES -- `int`, `decimal`, `varchar`, ... -- so
	// it cannot be found by node name. Take the first `identifier` as the name
	// and the first non-identifier child as the type.
	static vector<ParameterInfo> ExtractCreateFunctionArguments(TSNode node, const string &content) {
		vector<ParameterInfo> args;

		TSNode arg_list = FindChildByType(node, "function_arguments");
		if (ts_node_is_null(arg_list)) {
			return args;
		}
		uint32_t child_count = ts_node_child_count(arg_list);
		if (child_count > 1000) {
			return args;
		}
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(arg_list, i);
			if (ts_node_is_null(child)) {
				continue;
			}
			const char *child_type = ts_node_type(child);
			if (!child_type || strcmp(child_type, "function_argument") != 0) {
				continue; // "(" "," ")"
			}

			ParameterInfo info;
			uint32_t gc = ts_node_child_count(child);
			if (gc > 100) {
				continue;
			}
			for (uint32_t j = 0; j < gc; j++) {
				TSNode g = ts_node_child(child, j);
				if (ts_node_is_null(g)) {
					continue;
				}
				const char *gt = ts_node_type(g);
				if (!gt) {
					continue;
				}
				if (info.name.empty() && strcmp(gt, "identifier") == 0) {
					info.name = ExtractNodeText(g, content);
				} else if (info.type.empty() && strcmp(gt, "identifier") != 0) {
					info.type = ExtractNodeText(g, content);
				}
			}
			if (!info.name.empty()) {
				args.push_back(info);
			}
		}
		return args;
	}

	// The return type is the node AFTER `keyword_returns`, and like the argument
	// types its own node type varies with the SQL type named.
	static string ExtractCreateFunctionReturnType(TSNode node, const string &content) {
		uint32_t child_count = ts_node_child_count(node);
		if (child_count > 1000) {
			return "";
		}
		bool seen_returns = false;
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			if (ts_node_is_null(child)) {
				continue;
			}
			const char *child_type = ts_node_type(child);
			if (!child_type) {
				continue;
			}
			if (seen_returns) {
				return ExtractNodeText(child, content);
			}
			if (strcmp(child_type, "keyword_returns") == 0) {
				seen_returns = true;
			}
		}
		return "";
	}

	static vector<ParameterInfo> ExtractFunctionArguments(TSNode node, const string &content) {
		vector<ParameterInfo> args;

		// Find function_arguments or argument_list
		TSNode arg_list = FindChildByType(node, "function_arguments");
		if (ts_node_is_null(arg_list)) {
			arg_list = FindChildByType(node, "argument_list");
		}

		if (!ts_node_is_null(arg_list)) {
			uint32_t child_count = ts_node_child_count(arg_list);
			for (uint32_t i = 0; i < child_count; i++) {
				TSNode child = ts_node_child(arg_list, i);
				string child_type = ts_node_type(child);

				if (child_type != "," && child_type != "(" && child_type != ")") {
					ParameterInfo info;
					info.name = ExtractNodeText(child, content);
					info.type = ""; // SQL function args don't have explicit types
					info.is_optional = false;
					info.is_variadic = false;
					args.push_back(info);
				}
			}
		}

		return args;
	}

	// An invocation holds its arguments as direct children, with no argument-list
	// node. Skip the punctuation and the object_reference that names the function.
	// The clauses an aggregate can carry are direct children too, beside the
	// arguments: DISTINCT (keyword_distinct), ORDER BY (order_by) and a trailing
	// FILTER (filter_expression). They are not arguments (#404).
	static vector<ParameterInfo> ExtractInvocationArguments(TSNode node, const string &content) {
		vector<ParameterInfo> args;
		bool name_seen = false;
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);
			if (child_type == "," || child_type == "(" || child_type == ")") {
				continue;
			}
			if (child_type.rfind("keyword_", 0) == 0 || child_type == "order_by" || child_type == "filter_expression") {
				continue;
			}
			if (!name_seen && child_type == "object_reference") {
				name_seen = true;
				continue;
			}
			ParameterInfo info;
			info.name = ExtractNodeText(child, content);
			info.type = ""; // a call argument has no declared type
			info.is_optional = false;
			info.is_variadic = false;
			args.push_back(info);
		}
		return args;
	}

	static vector<ParameterInfo> ExtractWindowFunctionArgs(TSNode node, const string &content) {
		vector<ParameterInfo> args;

		// Extract both function arguments and window specification
		args = ExtractFunctionArguments(node, content);

		// Add window specification details
		TSNode window_spec = FindChildByType(node, "window_specification");
		if (!ts_node_is_null(window_spec)) {
			ParameterInfo window_info;
			window_info.name = "window_spec";
			window_info.type = "WINDOW";
			window_info.is_optional = false;
			window_info.is_variadic = false;
			args.push_back(window_info);
		}

		return args;
	}

	// `CREATE OR REPLACE FUNCTION` is the modifier a CREATE FUNCTION can carry,
	// and the grammar spells it as two separate keyword children rather than one
	// node: keyword_create, keyword_or, keyword_replace, keyword_function. Both
	// have to be present to report it, so `OR` alone in some other position
	// cannot produce a false "OR REPLACE".
	static vector<string> ExtractCreateFunctionModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		uint32_t child_count = ts_node_child_count(node);
		if (child_count > 1000) {
			return modifiers;
		}
		bool saw_or = false, saw_replace = false;
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			if (ts_node_is_null(child)) {
				continue;
			}
			const char *child_type = ts_node_type(child);
			if (!child_type) {
				continue;
			}
			if (strcmp(child_type, "keyword_or") == 0) {
				saw_or = true;
			} else if (strcmp(child_type, "keyword_replace") == 0) {
				saw_replace = true;
			}
		}
		if (saw_or && saw_replace) {
			modifiers.push_back("OR REPLACE");
		}
		return modifiers;
	}

	static vector<string> ExtractTableModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		// Look for constraint keywords, temporary keywords, etc.
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type == "keyword_temporary" || child_type == "keyword_temp") {
				modifiers.push_back("TEMPORARY");
			} else if (child_type == "keyword_materialized") {
				modifiers.push_back("MATERIALIZED");
			}
		}

		return modifiers;
	}

	static vector<string> ExtractViewModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		// Look for view-specific modifiers
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type == "keyword_materialized") {
				modifiers.push_back("MATERIALIZED");
			} else if (child_type == "keyword_temporary") {
				modifiers.push_back("TEMPORARY");
			}
		}

		return modifiers;
	}

	static vector<string> ExtractWindowModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		// Look for window function modifiers
		TSNode window_spec = FindChildByType(node, "window_specification");
		if (!ts_node_is_null(window_spec)) {
			// Check for PARTITION BY, ORDER BY, etc.
			if (!ts_node_is_null(FindChildByType(window_spec, "partition_by"))) {
				modifiers.push_back("PARTITIONED");
			}
			if (!ts_node_is_null(FindChildByType(window_spec, "order_by"))) {
				modifiers.push_back("ORDERED");
			}
		}

		return modifiers;
	}

	static vector<ParameterInfo> ExtractSelectParameters(TSNode node, const string &content) {
		vector<ParameterInfo> params;

		// Find SELECT clause columns
		TSNode select_expr = FindChildByType(node, "select_expression");
		if (!ts_node_is_null(select_expr)) {
			params = ExtractSelectColumns(select_expr, content);
		}

		return params;
	}

	static vector<string> ExtractSelectModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		// Check for DISTINCT, ORDER BY, LIMIT, etc.
		if (!ts_node_is_null(FindChildByType(node, "distinct"))) {
			modifiers.push_back("DISTINCT");
		}
		if (!ts_node_is_null(FindChildByType(node, "order_by"))) {
			modifiers.push_back("ORDERED");
		}
		if (!ts_node_is_null(FindChildByType(node, "limit"))) {
			modifiers.push_back("LIMITED");
		}
		if (!ts_node_is_null(FindChildByType(node, "where"))) {
			modifiers.push_back("FILTERED");
		}

		return modifiers;
	}

	static vector<ParameterInfo> ExtractInsertParameters(TSNode node, const string &content) {
		vector<ParameterInfo> params;

		// For INSERT, we could extract the columns being inserted
		// This is a simplified implementation

		return params;
	}

	static vector<ParameterInfo> ExtractUpdateParameters(TSNode node, const string &content) {
		vector<ParameterInfo> params;

		// For UPDATE, we could extract the columns being updated
		// This is a simplified implementation

		return params;
	}

	static vector<ParameterInfo> ExtractDeleteParameters(TSNode node, const string &content) {
		vector<ParameterInfo> params;

		// For DELETE, we could extract the conditions
		// This is a simplified implementation

		return params;
	}

	static vector<ParameterInfo> ExtractBinaryExpressionOperands(TSNode node, const string &content) {
		vector<ParameterInfo> operands;

		// Binary expressions typically have left and right operands
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			// Skip operators, focus on operands
			if (child_type != "=" && child_type != ">" && child_type != "<" && child_type != ">=" &&
			    child_type != "<=" && child_type != "!=" && child_type != "keyword_and" && child_type != "keyword_or") {
				ParameterInfo operand;
				operand.name = ExtractNodeText(child, content);
				operand.type = child_type;
				operand.is_optional = false;
				operand.is_variadic = false;
				operands.push_back(operand);
			}
		}

		return operands;
	}

	static vector<string> ExtractBinaryExpressionModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		// Extract the operator type
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type == "=" || child_type == ">" || child_type == "<" || child_type == ">=" ||
			    child_type == "<=" || child_type == "!=") {
				modifiers.push_back("COMPARISON");
				break;
			} else if (child_type == "keyword_and" || child_type == "keyword_or") {
				modifiers.push_back("LOGICAL");
				break;
			}
		}

		return modifiers;
	}

	static vector<ParameterInfo> ExtractTermComponents(TSNode node, const string &content) {
		vector<ParameterInfo> components;

		// Terms can contain various SQL components
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type != "," && child_type != "(" && child_type != ")") {
				ParameterInfo component;
				component.name = ExtractNodeText(child, content);
				component.type = child_type;
				component.is_optional = false;
				component.is_variadic = false;
				components.push_back(component);
			}
		}

		return components;
	}

	static vector<ParameterInfo> ExtractListItems(TSNode node, const string &content) {
		vector<ParameterInfo> items;

		// Lists contain comma-separated items
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type != ",") {
				ParameterInfo item;
				item.name = ExtractNodeText(child, content);
				item.type = child_type;
				item.is_optional = false;
				item.is_variadic = false;
				items.push_back(item);
			}
		}

		return items;
	}

	static TSNode FindChildByType(TSNode parent, const string &type) {
		uint32_t child_count = ts_node_child_count(parent);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(parent, i);
			if (string(ts_node_type(child)) == type) {
				return child;
			}
		}
		return {0};
	}

	static string ExtractNodeText(TSNode node, const string &content) {
		if (ts_node_is_null(node)) {
			return "";
		}

		uint32_t start = ts_node_start_byte(node);
		uint32_t end = ts_node_end_byte(node);

		if (start >= content.length() || end > content.length() || start >= end) {
			return "";
		}

		return content.substr(start, end - start);
	}

	static string DetermineSelectType(TSNode node, const string &content) {
		// Analyze SELECT statement to determine its type/complexity
		string node_text = ExtractNodeText(node, content);

		// Check for complex query patterns
		if (node_text.find("GROUP BY") != string::npos) {
			return "SELECT_AGGREGATE";
		} else if (node_text.find("JOIN") != string::npos) {
			return "SELECT_JOIN";
		} else if (node_text.find("WINDOW") != string::npos || node_text.find("OVER") != string::npos) {
			return "SELECT_WINDOW";
		} else if (node_text.find("UNION") != string::npos) {
			return "SELECT_UNION";
		} else if (node_text.find("WITH") != string::npos) {
			return "SELECT_CTE";
		} else if (node_text.find("COUNT(") != string::npos || node_text.find("SUM(") != string::npos ||
		           node_text.find("AVG(") != string::npos || node_text.find("MAX(") != string::npos ||
		           node_text.find("MIN(") != string::npos) {
			return "SELECT_FUNCTION";
		} else {
			return "SELECT_SIMPLE";
		}
	}
};

//==============================================================================
// SQL Variable/Column Extraction
//==============================================================================

template <>
struct SQLNativeExtractor<NativeExtractionStrategy::VARIABLE_WITH_TYPE> {
	static NativeContext Extract(TSNode node, const string &content) {
		NativeContext context;
		try {
			string node_type = ts_node_type(node);

			if (node_type == "column_definition") {
				context.signature_type = ExtractColumnType(node, content);
				context.parameters.clear();
				context.modifiers = ExtractColumnModifiers(node, content);
			} else if (node_type == "parameter") {
				context.signature_type = "PARAMETER";
				context.parameters.clear();
				context.modifiers.clear();
			} else if (node_type == "identifier") {
				context.signature_type = "IDENTIFIER";
				context.parameters.clear();
				context.modifiers.clear();
			} else if (node_type == "field") {
				context.signature_type = "FIELD";
				context.parameters.clear();
				context.modifiers.clear();
			} else if (node_type == "object_reference") {
				context.signature_type = "REFERENCE";
				context.parameters.clear();
				context.modifiers = ExtractReferenceModifiers(node, content);
			} else if (node_type == "relation") {
				context.signature_type = "RELATION";
				context.parameters.clear();
				context.modifiers.clear();
			} else if (node_type == "literal") {
				context.signature_type = "LITERAL";
				context.parameters.clear();
				context.modifiers =
				    SQLNativeExtractor<NativeExtractionStrategy::VARIABLE_WITH_TYPE>::ExtractLiteralModifiers(node,
				                                                                                              content);
			} else if (node_type == "column") {
				context.signature_type = "COLUMN";
				context.parameters.clear();
				context.modifiers.clear();
			} else if (node_type == "varchar" || node_type == "keyword_varchar" || node_type == "bigint" ||
			           node_type.find("keyword_") == 0) {
				context.signature_type = "TYPE";
				context.parameters.clear();
				context.modifiers =
				    SQLNativeExtractor<NativeExtractionStrategy::VARIABLE_WITH_TYPE>::ExtractTypeModifiers(node,
				                                                                                           content);
			} else {
				context.signature_type = "";
				context.parameters.clear();
				context.modifiers.clear();
			}
		} catch (...) {
			context.signature_type = "";
			context.parameters.clear();
			context.modifiers.clear();
		}
		return context;
	}

	// Public static methods for reuse
	static string ExtractColumnType(TSNode node, const string &content) {
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type == "bigint" || child_type == "varchar" || child_type == "int" || child_type == "decimal" ||
			    child_type == "timestamp" || child_type == "keyword_text" || child_type == "smallint" ||
			    child_type == "double" || child_type == "float" || child_type == "char" || child_type == "time" ||
			    child_type == "interval") {
				return ExtractNodeText(child, content);
			}
		}
		return "";
	}

	static vector<string> ExtractColumnModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type == "keyword_primary" || child_type == "keyword_key") {
				modifiers.push_back("PRIMARY_KEY");
			} else if (child_type == "keyword_unique") {
				modifiers.push_back("UNIQUE");
			} else if (child_type == "keyword_not" || child_type == "keyword_null") {
				modifiers.push_back("NOT_NULL");
			} else if (child_type == "keyword_default") {
				modifiers.push_back("DEFAULT");
			}
		}

		return modifiers;
	}

	static vector<string> ExtractReferenceModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		// For object references like "table.column", we could analyze the structure
		string node_text = ExtractNodeText(node, content);
		if (node_text.find('.') != string::npos) {
			modifiers.push_back("QUALIFIED");
		}

		return modifiers;
	}

	static vector<string> ExtractLiteralModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		// tree-sitter-sql emits one `literal` node for every kind, so the kind
		// comes from its content: TRUE / FALSE carry a keyword child, a string
		// starts with a quote, a number with a digit or a point. NULL (a
		// keyword_null child) is none of these. A sign belongs to the number
		// (-1 is one literal), and E'...' is an escape string (#404).
		TSNode first = ts_node_child(node, 0);
		string first_type = ts_node_child_count(node) > 0 ? ts_node_type(first) : "";
		string text = ExtractNodeText(node, content);
		bool escape_string = text.size() > 1 && (text[0] == 'E' || text[0] == 'e') && text[1] == '\'';
		size_t digits_at = (!text.empty() && (text[0] == '-' || text[0] == '+')) ? 1 : 0;
		if (first_type == "keyword_true" || first_type == "keyword_false") {
			modifiers.push_back("BOOLEAN");
		} else if ((!text.empty() && text[0] == '\'') || escape_string) {
			modifiers.push_back("STRING");
		} else if (text.size() > digits_at &&
		           (isdigit(static_cast<unsigned char>(text[digits_at])) || text[digits_at] == '.')) {
			modifiers.push_back("NUMBER");
		} else {
			modifiers.push_back("GENERIC");
		}

		return modifiers;
	}

	static vector<string> ExtractTypeModifiers(TSNode node, const string &content) {
		vector<string> modifiers;

		string node_type = ts_node_type(node);
		if (node_type.find("keyword_") == 0) {
			modifiers.push_back("KEYWORD");
		}

		string node_text = ExtractNodeText(node, content);
		if (node_text.find("VARCHAR") != string::npos) {
			modifiers.push_back("STRING_TYPE");
		} else if (node_text.find("INT") != string::npos) {
			modifiers.push_back("INTEGER_TYPE");
		}

		return modifiers;
	}

	static string ExtractNodeText(TSNode node, const string &content) {
		if (ts_node_is_null(node)) {
			return "";
		}

		uint32_t start = ts_node_start_byte(node);
		uint32_t end = ts_node_end_byte(node);

		if (start >= content.length() || end > content.length() || start >= end) {
			return "";
		}

		return content.substr(start, end - start);
	}
};

//==============================================================================
// SQL Class/Schema Extraction (for CREATE statements with schema definitions)
//==============================================================================

template <>
struct SQLNativeExtractor<NativeExtractionStrategy::CLASS_WITH_METHODS> {
	static NativeContext Extract(TSNode node, const string &content) {
		NativeContext context;
		try {
			string node_type = ts_node_type(node);

			if (node_type == "create_table") {
				context.signature_type = "TABLE";
				context.parameters = ExtractTableColumns(node, content);
				context.modifiers = ExtractTableConstraints(node, content);
			} else if (node_type == "create_view") {
				context.signature_type = "VIEW";
				context.parameters = ExtractViewColumns(node, content);
				context.modifiers.clear();
			} else {
				context.signature_type = "";
				context.parameters.clear();
				context.modifiers.clear();
			}
		} catch (...) {
			context.signature_type = "";
			context.parameters.clear();
			context.modifiers.clear();
		}
		return context;
	}

	// Reuse public methods from FUNCTION_WITH_PARAMS specialization
	static vector<ParameterInfo> ExtractTableColumns(TSNode node, const string &content) {
		return SQLNativeExtractor<NativeExtractionStrategy::FUNCTION_WITH_PARAMS>::ExtractTableColumns(node, content);
	}

	static vector<ParameterInfo> ExtractViewColumns(TSNode node, const string &content) {
		return SQLNativeExtractor<NativeExtractionStrategy::FUNCTION_WITH_PARAMS>::ExtractViewColumns(node, content);
	}

	static vector<string> ExtractTableConstraints(TSNode node, const string &content) {
		vector<string> constraints;

		// Look for constraint definitions
		uint32_t child_count = ts_node_child_count(node);
		for (uint32_t i = 0; i < child_count; i++) {
			TSNode child = ts_node_child(node, i);
			string child_type = ts_node_type(child);

			if (child_type == "constraint" || child_type == "constraints") {
				constraints.push_back("CONSTRAINT");
			} else if (child_type == "keyword_primary") {
				constraints.push_back("PRIMARY_KEY");
			} else if (child_type == "keyword_foreign") {
				constraints.push_back("FOREIGN_KEY");
			} else if (child_type == "keyword_unique") {
				constraints.push_back("UNIQUE");
			}
		}

		return constraints;
	}
};

//==============================================================================
// SQL Async/Stored Procedure Extraction
//==============================================================================

template <>
struct SQLNativeExtractor<NativeExtractionStrategy::ASYNC_FUNCTION> {
	static NativeContext Extract(TSNode node, const string &content) {
		// SQL doesn't have async functions in the traditional sense
		// Return empty context for this strategy
		return NativeContext();
	}
};

//==============================================================================
// SQL Arrow Function Extraction (for lambda expressions or similar)
//==============================================================================

template <>
struct SQLNativeExtractor<NativeExtractionStrategy::ARROW_FUNCTION> {
	static NativeContext Extract(TSNode node, const string &content) {
		// SQL doesn't have arrow functions
		// Return empty context for this strategy
		return NativeContext();
	}
};

//==============================================================================
// SQL Inheritance Extraction (for CREATE TYPE with inheritance)
//==============================================================================

template <>
struct SQLNativeExtractor<NativeExtractionStrategy::CLASS_WITH_INHERITANCE> {
	static NativeContext Extract(TSNode node, const string &content) {
		NativeContext context;
		try {
			string node_type = ts_node_type(node);

			if (node_type == "create_type") {
				context.signature_type = "TYPE";
				context.parameters.clear();
				context.modifiers.clear();
			} else {
				context.signature_type = "";
				context.parameters.clear();
				context.modifiers.clear();
			}
		} catch (...) {
			context.signature_type = "";
			context.parameters.clear();
			context.modifiers.clear();
		}
		return context;
	}
};

//==============================================================================
// SQL Function with Decorators (for stored procedures with attributes)
//==============================================================================

template <>
struct SQLNativeExtractor<NativeExtractionStrategy::FUNCTION_WITH_DECORATORS> {
	static NativeContext Extract(TSNode node, const string &content) {
		// SQL doesn't typically have decorators like Python
		// Return empty context for this strategy
		return NativeContext();
	}
};

// Specialization for FUNCTION_CALL (SQL function calls)
template <>
struct SQLNativeExtractor<NativeExtractionStrategy::FUNCTION_CALL> {
	static NativeContext Extract(TSNode node, const string &content) {
		NativeContext context;
		context.signature_type = "sql_function_call"; // Placeholder
		return context;
	}
};

// Specialization for CUSTOM (SQL custom extraction)
template <>
struct SQLNativeExtractor<NativeExtractionStrategy::CUSTOM> {
	static NativeContext Extract(TSNode node, const string &content) {
		NativeContext context;
		context.signature_type = "sql_custom"; // Placeholder
		return context;
	}
};

// Note: Template trait specialization for SQLAdapter is defined in native_context_extraction.hpp

} // namespace duckdb
