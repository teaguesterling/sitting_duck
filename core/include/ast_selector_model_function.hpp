#pragma once

#include "duckdb.hpp"
#include "selector_model.hpp"

namespace duckdb {

//! The css parse of one selector, as model nodes. An unparseable selector gives no nodes.
vector<SelectorNode> ParseSelectorNodes(const string &selector);

//! Registers ast_selector_model_cpp_rows(selector): the SelectorModel of one selector as
//! LIST(STRUCT(relation, row_text)). The table macro ast_selector_model_cpp wraps it.
void RegisterASTSelectorModelFunction(ExtensionLoader &loader);

} // namespace duckdb
