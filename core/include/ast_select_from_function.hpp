#pragma once

#include "duckdb.hpp"

namespace duckdb {

//! Registers ast_select_from(source, selector): validates the selector in C++ at bind time,
//! then replaces itself with the generated unguarded macro.
void RegisterASTSelectFromFunction(ExtensionLoader &loader);

} // namespace duckdb
