#pragma once

// Selector validations 1-14 of ast_select_from, run in C++ on the SelectorModel
// (tracker/features/046). Each check follows one *_validation CTE of the macro in
// css_selectors.sql, in the order of its `selector_guard` COALESCE, and returns the
// macro's message byte for byte.
//
// No DuckDB headers, and no SQL text in the checks: a native executor must be able to
// run the same validations. What the macro reads from the catalog (custom predicate
// macros, the semantic vocabulary) reaches the checks through SelectorCheckEnv.

#include "selector_model.hpp"

#include <functional>
#include <string>
#include <vector>

namespace duckdb {

//! What checks 1-14 need to know that is not in the selector.
struct SelectorCheckEnv {
	//! Is a function or macro of this name registered? (the macro asks duckdb_functions())
	std::function<bool(const std::string &)> function_exists;
	//! Does semantic_type_code(upper_name) return a code? (a full semantic type name)
	std::function<bool(const std::string &)> is_semantic_type_name;
	//! is_semantic_type(<definition function | class | module code>, upper_class), for :is-scope(.x)
	std::function<bool(const std::string &)> is_scope_class;
	//! The alias column of ast_semantic_aliases(), upper case, in table order.
	std::vector<std::string> semantic_aliases;
};

//! A check failure. `conversion` marks the one failure that is not an
//! `Invalid Input Error`: an :nth-*() argument that overflows INTEGER, which the macro
//! reports as a CAST error.
struct SelectorCheckFailure {
	bool failed = false;
	bool conversion = false;
	std::string message;
};

//! Run checks 1-14 in the order of the macro's selector_guard. The first failing check wins.
SelectorCheckFailure CheckSelectorModel(const SelectorModel &model, const SelectorCheckEnv &env);

} // namespace duckdb
