// ast_select_from(source, selector): the selector engine, as a table function with bind_replace
// (tracker/features/046, #160 phase 1b).
//
// At bind time it parses the selector once and runs validations 1-14 in C++
// (selector_validation.cpp). A bad selector raises there, so EXPLAIN and PREPARE raise too.
// Then it returns `SELECT * FROM ast_select_from_unguarded(source, selector)`: the macro's
// own text, generated from css_selectors.sql without the SQL-side checks 1-14. Checks 15-16
// read the source, so they stay in that macro (#89).
//
// The source and the selector must be constants: the checks run once, at bind time.
// The pattern is DuckDB's query_table (duckdb/src/function/table/query_function.cpp): the
// replacement is a SubqueryRef over parsed SQL, so a CTE name or `__ast_src` still resolves.

#include "ast_select_from_function.hpp"
#include "ast_selector_model_function.hpp"
#include "function_doc_helper.hpp"
#include "include/semantic_aliases.hpp"
#include "include/semantic_types.hpp"
#include "selector_model.hpp"
#include "selector_validation.hpp"

#include "duckdb/catalog/catalog.hpp"
#include "duckdb/catalog/catalog_entry/schema_catalog_entry.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/exception/conversion_exception.hpp"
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

unique_ptr<TableRef> SelectFromBindReplace(ClientContext &context, TableFunctionBindInput &input) {
	if (input.inputs[0].IsNull() || input.inputs[1].IsNull()) {
		throw InvalidInputException("ast_select: the source and the selector must not be NULL.");
	}
	const string source = input.inputs[0].ToString();
	const string selector = input.inputs[1].ToString();

	SelectorModel model = BuildSelectorModel(ParseSelectorNodes(selector));
	SelectorCheckFailure failure = CheckSelectorModel(model, MakeCheckEnv(context));
	if (failure.failed) {
		if (failure.conversion) {
			throw ConversionException("%s", failure.message);
		}
		throw InvalidInputException("%s", failure.message);
	}

	string sql = "SELECT * FROM ast_select_from_unguarded(" + SqlLiteral(source) + ", " + SqlLiteral(selector) + ")";
	Parser parser(context);
	parser.ParseQuery(sql);
	if (parser.statements.size() != 1 || parser.statements[0]->type != StatementType::SELECT_STATEMENT) {
		throw InternalException("ast_select_from: the generated SQL is not one SELECT");
	}
	auto select = unique_ptr_cast<SQLStatement, SelectStatement>(std::move(parser.statements[0]));
	return make_uniq<SubqueryRef>(std::move(select));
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
}

} // namespace duckdb
