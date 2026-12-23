#pragma once

#include "duckdb.hpp"

namespace duckdb {

//! Registers ast_selector_model_cpp_rows(selector): the SelectorModel of one selector as
//! LIST(STRUCT(relation, row_text)). The table macro ast_selector_model_cpp wraps it.
void RegisterASTSelectorModelFunction(ExtensionLoader &loader);

} // namespace duckdb
