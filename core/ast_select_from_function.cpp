// ast_select_from(source, selector): the selector engine, as a table function with bind_replace
// (tracker/features/046, #160 phase 1b).
//
// At bind time it parses the selector once and runs validations 1-14 in C++
// (selector_validation.cpp). A bad selector raises there, so EXPLAIN and PREPARE raise too.
// Then it returns SQL, in one of two ways (#160 phase 2a):
//   - a type, #id or .class selector, or a list of them: the macro's own blocks, specialised to
//     this selector (select_specialise.cpp). The selector relations are constants and the unused
//     blocks are stubs, so DuckDB plans a small query.
//   - any other selector: `SELECT * FROM ast_select_from_unguarded(source, selector)`, the macro
//     text generated from css_selectors.sql without checks 1-14.
// Checks 15-16 read the source, so they stay in every query that needs them (#89).
//
// The source and the selector must be constants: the checks run once, at bind time.
// The pattern is DuckDB's query_table (duckdb/src/function/table/query_function.cpp): the
// replacement is a SubqueryRef over parsed SQL, so a CTE name or `__ast_src` still resolves.

#include "ast_select_from_function.hpp"
#include "ast_selector_model_function.hpp"
#include "function_doc_helper.hpp"
#include "include/semantic_aliases.hpp"
#include "include/semantic_types.hpp"
#include "select_specialise.hpp"
#include "selector_model.hpp"
#include "selector_validation.hpp"

#include "duckdb/catalog/catalog.hpp"
#include "duckdb/catalog/catalog_entry/schema_catalog_entry.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/exception/conversion_exception.hpp"
#include "duckdb/common/vector_operations/binary_executor.hpp"
#include "duckdb/function/scalar_function.hpp"
#include "duckdb/function/table_function.hpp"
#include "duckdb/parser/parser.hpp"
#include "duckdb/parser/statement/select_statement.hpp"
#include "duckdb/parser/tableref/subqueryref.hpp"

namespace duckdb {

namespace {

//! Is a function or macro of this name registered, in any schema? (duckdb_functions())
bool FunctionExists(ClientContext &context, const string &name) {
	bool found = false;
	auto schemas = Catalog::GetAllSchemas(context);
	for (auto &schema : schemas) {
		for (auto type : {CatalogType::MACRO_ENTRY, CatalogType::TABLE_MACRO_ENTRY, CatalogType::SCALAR_FUNCTION_ENTRY,
		                  CatalogType::TABLE_FUNCTION_ENTRY, CatalogType::AGGREGATE_FUNCTION_ENTRY}) {
			schema.get().Scan(context, type, [&](CatalogEntry &entry) { found = found || entry.name == name; });
		}
	}
	return found;
}

SelectorCheckEnv MakeCheckEnv(ClientContext &context) {
	SelectorCheckEnv env;
	env.function_exists = [&context](const std::string &name) { return FunctionExists(context, name); };
	env.is_semantic_type_name = [](const std::string &upper) {
		return SemanticTypes::GetSemanticTypeCode(upper) != 255;
	};
	env.is_scope_class = [](const std::string &upper) {
		for (const char *kind : {"DEFINITION_FUNCTION", "DEFINITION_CLASS", "DEFINITION_MODULE"}) {
			bool known = false;
			uint8_t base = SemanticTypes::GetSemanticTypeCode(kind) & 0xFC;
			if (MatchSemanticAlias(base, upper, known)) {
				return true;
			}
		}
		return false;
	};
	for (idx_t i = 0; i < SEMANTIC_ALIAS_COUNT; i++) {
		env.semantic_aliases.emplace_back(SEMANTIC_ALIASES[i].alias);
	}
	return env;
}

string SqlLiteral(const string &s) {
	string out = "'";
	for (auto c : s) {
		out += c == '\'' ? "''" : string(1, c);
	}
	return out + "'";
}

//! Parse and check the selector, then build the SQL that ast_select_from runs. Raises for a bad selector.
//! `specialised` is true when the SQL is the specialised one, false for the unguarded macro call.
string BuildSelectSql(ClientContext &context, const string &source, const string &selector, bool &specialised) {
	SelectorModel model = BuildSelectorModel(ParseSelectorNodes(selector));
	SelectorCheckFailure failure = CheckSelectorModel(model, MakeCheckEnv(context));
	if (failure.failed) {
		if (failure.conversion) {
			throw ConversionException("%s", failure.message);
		}
		throw InvalidInputException("%s", failure.message);
	}
	string sql;
	specialised = SpecialiseSelect(model, SqlLiteral(source), sql);
	if (!specialised) {
		sql = "SELECT * FROM ast_select_from_unguarded(" + SqlLiteral(source) + ", " + SqlLiteral(selector) + ")";
	}
	return sql;
}

unique_ptr<TableRef> SelectFromBindReplace(ClientContext &context, TableFunctionBindInput &input) {
	if (input.inputs[0].IsNull() || input.inputs[1].IsNull()) {
		throw InvalidInputException("ast_select: the source and the selector must not be NULL.");
	}
	bool specialised = false;
	string sql = BuildSelectSql(context, input.inputs[0].ToString(), input.inputs[1].ToString(), specialised);
	Parser parser(context);
	parser.ParseQuery(sql);
	if (parser.statements.size() != 1 || parser.statements[0]->type != StatementType::SELECT_STATEMENT) {
		throw InternalException("ast_select_from: the generated SQL is not one SELECT");
	}
	auto select = unique_ptr_cast<SQLStatement, SelectStatement>(std::move(parser.statements[0]));
	return make_uniq<SubqueryRef>(std::move(select));
}

//! ast_select_from_sql(source, selector): the specialised SQL, or NULL when the selector falls back.
void SelectFromSqlExecute(DataChunk &args, ExpressionState &state, Vector &result) {
	auto &context = state.GetContext();
	BinaryExecutor::Execute<string_t, string_t, string_t>(
	    args.data[0], args.data[1], result, args.size(), [&](string_t source, string_t selector) {
		    bool specialised = false;
		    string sql = BuildSelectSql(context, source.GetString(), selector.GetString(), specialised);
		    return StringVector::AddString(result, specialised ? sql : string());
	    });
}

} // namespace

void RegisterASTSelectFromFunction(ExtensionLoader &loader) {
	TableFunction function("ast_select_from", {LogicalType::VARCHAR, LogicalType::VARCHAR}, nullptr, nullptr);
	function.bind_replace = SelectFromBindReplace;
	RegisterDocumentedTableFunction(
	    loader, function,
	    "Run a CSS-like selector over a pre-parsed AST table. The source is a table or CTE name and the "
	    "selector is a constant string; a malformed selector raises when the query is bound.",
	    {"source", "selector"}, {"SELECT * FROM ast_select_from('my_ast', '.fn:has(.call)')"},
	    {"sitting_duck", "selectors"});

	ScalarFunction sql_function("ast_select_from_sql", {LogicalType::VARCHAR, LogicalType::VARCHAR},
	                            LogicalType::VARCHAR, SelectFromSqlExecute);
	sql_function.SetFallible();
	RegisterDocumentedScalarFunction(loader, sql_function,
	                                 "Debug: the specialised SQL that ast_select_from runs for a simple selector "
	                                 "(a type, #id or .class, or a list of them), or an empty string when it runs the "
	                                 "unguarded macro. Raises for a bad selector, as ast_select_from does.",
	                                 {"source", "selector"}, {"SELECT ast_select_from_sql('my_ast', '.fn')"},
	                                 {"sitting_duck", "debug"});
}

} // namespace duckdb
