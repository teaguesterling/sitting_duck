#pragma once

// The specialising SQL generator of ast_select_from (tracker/features/046, #160 phase 2a).
//
// It is a backend over the SelectorModel: the model stays free of SQL, and a native executor
// can read the same model. This header and select_specialise.cpp include nothing from DuckDB.

#include "selector_model.hpp"

#include <string>

namespace duckdb {

//! The selector is in the 2a set: a type, #id or .class (or a list of them), with no combinator,
//! :has, :not, attribute, pseudo-class or pseudo-element.
bool IsSimpleSelector(const SelectorModel &model);

//! The macro's own SQL for one selector over `source`, with the selector relations as constants and
//! the blocks the selector does not use as stubs or left out. Returns false, and leaves `sql`
//! empty, when the selector is outside the 2a set: the caller then runs the unguarded macro.
//! `source` is the SQL literal of the source name, quotes included.
bool SpecialiseSelect(const SelectorModel &model, const std::string &source_literal, std::string &sql);

} // namespace duckdb
