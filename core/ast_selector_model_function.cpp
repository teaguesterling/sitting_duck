// ast_selector_model_cpp_rows(selector): the C++ SelectorModel of one selector, in the
// shape of the ast_selector_model macro, for the parity test (tracker/features/046).
//
// This file is the only place where the selector parse meets DuckDB. The parse
// uses the same call as parse_ast_list(selector, 'css'), so the nodes equal the macro's
// `sel` relation. Everything after the parse is selector_model.cpp, which has no DuckDB
// types and no SQL text.

#include "ast_selector_model_function.hpp"
#include "unified_ast_backend.hpp"
#include "selector_model.hpp"
#include "function_doc_helper.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/function/scalar_function.hpp"

namespace duckdb {

static vector<SelectorNode> ParseSelectorNodes(const string &selector) {
	vector<SelectorNode> nodes;
	ASTResult result;
	try {
		result = UnifiedASTBackend::ParseToASTResult(selector, "css", "<inline>", ExtractionConfig());
	} catch (const InvalidInputException &) {
		return nodes; // parse_ast_list gives NULL for this row: an empty `sel`
	}
	for (const auto &n : result.nodes) {
		SelectorNode node;
		node.node_id = n.node_id;
		node.has_parent = n.parent_index >= 0;
		node.parent_id = n.parent_index;
		node.type = n.type_raw;
		node.name = n.name_raw;
		node.depth = n.node_depth;
		node.sibling_index = n.legacy_sibling_index;
		node.descendant_count = n.legacy_descendant_count;
		node.has_peek = !n.peek.empty();
		node.peek = n.peek;
		nodes.push_back(std::move(node));
	}
	return nodes;
}

//! A cell as a DuckDB value. The struct text of a row then equals CAST(row AS VARCHAR) in SQL.
static Value CellToValue(const SelectorCell &cell) {
	switch (cell.kind) {
	case SelectorCell::Kind::Int:
		return Value::BIGINT(cell.int_value);
	case SelectorCell::Kind::Bool:
		return Value::BOOLEAN(cell.bool_value);
	case SelectorCell::Kind::Text:
		return Value(cell.text_value);
	default:
		return Value(LogicalType::VARCHAR);
	}
}

static LogicalType ModelRowType() {
	return LogicalType::STRUCT({{"relation", LogicalType::VARCHAR}, {"row_text", LogicalType::VARCHAR}});
}

static void SelectorModelExecute(DataChunk &args, ExpressionState &state, Vector &result) {
	auto &selector_vector = args.data[0];
	idx_t count = args.size();
	UnifiedVectorFormat format;
	selector_vector.ToUnifiedFormat(count, format);
	auto selectors = UnifiedVectorFormat::GetData<string_t>(format);

	for (idx_t i = 0; i < count; i++) {
		auto idx = format.sel->get_index(i);
		// A NULL selector gives no rows. It is outside the model (see tracker/features/046).
		if (!format.validity.RowIsValid(idx)) {
			result.SetValue(i, Value::LIST(ModelRowType(), vector<Value>()));
			continue;
		}
		SelectorModel model = BuildSelectorModel(ParseSelectorNodes(selectors[idx].GetString()));

		vector<Value> rows;
		for (const auto &relation : model.relations) {
			for (const auto &row : relation.rows) {
				child_list_t<Value> fields;
				for (idx_t c = 0; c < relation.columns.size(); c++) {
					fields.emplace_back(relation.columns[c], CellToValue(row[c]));
				}
				child_list_t<Value> out;
				out.emplace_back("relation", Value(relation.name));
				out.emplace_back("row_text", Value(Value::STRUCT(std::move(fields)).ToString()));
				rows.push_back(Value::STRUCT(std::move(out)));
			}
		}
		result.SetValue(i, Value::LIST(ModelRowType(), std::move(rows)));
	}
}

void RegisterASTSelectorModelFunction(ExtensionLoader &loader) {
	ScalarFunction func("ast_selector_model_cpp_rows", {LogicalType::VARCHAR}, LogicalType::LIST(ModelRowType()),
	                    SelectorModelExecute);
	// ParseToASTResult can raise InternalException, as in parse_ast_list.
	func.SetFallible();
	RegisterDocumentedScalarFunction(loader, func,
	                                 "Debug: the C++ selector model of one selector, as rows of (relation, row_text). "
	                                 "Used by the parity test; wrapped by the macro ast_selector_model_cpp.",
	                                 {"selector"}, {}, {"sitting_duck", "debug"});
}

} // namespace duckdb
