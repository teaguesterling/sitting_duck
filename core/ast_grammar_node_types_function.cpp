// ============================================================================
// ast_grammar_node_types(language) -> VARCHAR[] — every node type a grammar defines
// ============================================================================
// The list of types a parse in this language can emit in read_ast's `type`
// column. It comes from the grammar's own symbol table (tree-sitter), so it
// is complete by construction, which ast_type_map is not: ast_type_map lists
// the types a .def file configures, and lacks real types in 20 of 28 builtin
// languages (measured 2026-11-26 against test/data; java switch_block, php
// match). A guard built on ast_type_map would refuse valid selectors.
//
// The selector linter (tracker/features/060) uses it to warn about a node type
// the target language does not define. ast_select itself does not check types:
// a typo such as `function_defintion` matches nothing (#313, documented in
// docs/reference/node-type-selectors.md).
//
// CONTENTS. Every symbol name, named and anonymous (read_ast emits both: an
// anonymous `def` or `(` node has that text as its type), plus `ERROR`. The
// error node is the builtin symbol ts_builtin_sym_error, which lies outside
// 0..symbol_count-1, so it is added by hand. Duplicates (one name, several
// symbol ids) are removed, and the list is sorted.
//
// NULL, NOT AN ERROR, FOR A LANGUAGE WITHOUT A GRAMMAR. duckdb parses with
// DuckDB's own parser and has no symbol table; an unknown language name has
// none either. `sql` is a different language from `duckdb`: it is the
// tree-sitter-sql grammar, and has a list. NULL lets a caller exempt such a language rather than refuse
// every type in it. (ast_supported_languages_function.cpp tells duckdb apart
// by name the same way.)
// ============================================================================

#include "duckdb.hpp"
#include "duckdb_compat.hpp"
#include "function_doc_helper.hpp"
#include "language_adapter.hpp"

#include <tree_sitter/api.h>

#include <algorithm>

namespace duckdb {

// The sorted, deduplicated symbol names of `language`'s grammar, or false when
// the language has no tree-sitter grammar.
static bool GrammarNodeTypes(const string &language, vector<string> &types) {
	auto &registry = LanguageAdapterRegistry::GetInstance();
	auto adapter = registry.CreateAdapter(language);
	if (!adapter || adapter->GetLanguageName() == "duckdb") {
		return false;
	}
	// The TSLanguage is the grammar's static table; it outlives the adapter.
	const TSLanguage *ts_language = ts_parser_language(adapter->GetParser());
	if (!ts_language) {
		return false;
	}
	uint32_t symbol_count = ts_language_symbol_count(ts_language);
	types.reserve(symbol_count + 1);
	for (uint32_t symbol = 0; symbol < symbol_count; symbol++) {
		const char *name = ts_language_symbol_name(ts_language, static_cast<TSSymbol>(symbol));
		if (name) {
			types.emplace_back(name);
		}
	}
	types.emplace_back("ERROR");
	std::sort(types.begin(), types.end());
	types.erase(std::unique(types.begin(), types.end()), types.end());
	return true;
}

static void ASTGrammarNodeTypesFunction(DataChunk &args, ExpressionState &state, Vector &result) {
	D_ASSERT(args.ColumnCount() == 1);
	// One chunk usually repeats a few languages; build each list once.
	unordered_map<string, Value> lists;
	for (idx_t row = 0; row < args.size(); row++) {
		auto input = args.data[0].GetValue(row);
		if (input.IsNull()) {
			result.SetValue(row, Value(LogicalType::LIST(LogicalType::VARCHAR)));
			continue;
		}
		auto language = input.GetValue<string>();
		auto cached = lists.find(language);
		if (cached == lists.end()) {
			vector<string> types;
			Value list(LogicalType::LIST(LogicalType::VARCHAR));
			if (GrammarNodeTypes(language, types)) {
				vector<Value> values;
				values.reserve(types.size());
				for (auto &type : types) {
					values.emplace_back(Value(type));
				}
				list = Value::LIST(LogicalType::VARCHAR, std::move(values));
			}
			cached = lists.emplace(language, std::move(list)).first;
		}
		result.SetValue(row, cached->second);
	}
}

void RegisterASTGrammarNodeTypesFunction(ExtensionLoader &loader) {
	ScalarFunction grammar_node_types("ast_grammar_node_types", {LogicalType::VARCHAR},
	                                  LogicalType::LIST(LogicalType::VARCHAR), ASTGrammarNodeTypesFunction);
	RegisterDocumentedScalarFunction(
	    loader, grammar_node_types,
	    "Every node type the language's grammar defines, named and anonymous, plus ERROR: the values read_ast can "
	    "emit in its type column. Read from the grammar's own symbol table, so unlike ast_type_map it is complete. "
	    "NULL for a language with no tree-sitter grammar (duckdb) or an unknown name. Aliases resolve as in read_ast.",
	    {"language"},
	    {"SELECT list_contains(ast_grammar_node_types('python'), 'function_definition')",
	     "SELECT len(ast_grammar_node_types('java'))"},
	    {"sitting_duck", "metadata"});
}

} // namespace duckdb
