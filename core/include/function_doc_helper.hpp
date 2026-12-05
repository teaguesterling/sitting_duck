#pragma once

#include "duckdb/main/extension/extension_loader.hpp"
#include "duckdb/parser/parsed_data/create_scalar_function_info.hpp"
#include "duckdb/parser/parsed_data/create_table_function_info.hpp"

namespace duckdb {

//! The argument types of a function, across the DuckDB versions this extension builds
//! against. Two shapes exist, both measured in duckdb/src/include/duckdb/function/function.hpp
//! rather than assumed:
//!
//!   v1.5.4 and earlier   SimpleFunction carries a PUBLIC member:
//!                        `vector<LogicalType> arguments;`
//!   DuckDB main (v2.0)   that member is GONE. Arguments live in a PROTECTED
//!                        FunctionSignature reached through GetSignature(), whose
//!                        parameters each carry their own type:
//!                        SimpleFunction::GetSignature() ->
//!                        FunctionSignature::GetParameters() -> FunctionParameter::GetType()
//!
//! FunctionDescription::parameter_types is still vector<LogicalType> on both lines, so
//! only the read side differs. This is what broke the DuckDB-main canary: the header
//! reached for `.arguments` directly, which does not compile on the v2.0 line.
//!
//! A SET'S ELEMENTS MAY BE POINTERS. ScalarFunctionSet::functions holds values on
//! v1.5.4 but `shared_ptr<const ScalarFunction>` on main (TableFunctionSet likewise,
//! with `shared_ptr<const TableFunction, true>`), so the element handed to us is
//! sometimes a smart pointer carrying neither member. ArgumentTypesOf() answers the
//! API question for a function REFERENCE; GetArgumentTypes() dereferences first where
//! that is possible. Both axes are needed: value/pointer times old/new API is four
//! combinations, and a test covering only the two value shapes passes while main's
//! set variants fail to compile -- measured, that is exactly what happened here.
//!
//! THERE IS DELIBERATELY NO CATCH-ALL OVERLOAD. An earlier version of this header had
//! one returning `{}`. That compiles against ANY future API and silently registers
//! functions with EMPTY parameter_types -- documentation disappearing with no build
//! anywhere reporting it, and this repo's own function_documentation.test asserts
//! descriptions, examples and parameter NAMES but never parameter_types, so nothing
//! would go red. Without the fallback, a DuckDB carrying neither shape fails to compile
//! with an error naming this function. Do not add a fallback to make a build go green;
//! add the shape that build actually has.
template <typename F>
auto ArgumentTypesOf(const F &fn, int) -> decltype(fn.arguments) {
	return fn.arguments;
}

template <typename F>
auto ArgumentTypesOf(const F &fn, long) -> decltype(fn.GetSignature(), vector<LogicalType>()) {
	vector<LogicalType> types;
	for (auto &parameter : fn.GetSignature().GetParameters()) {
		types.push_back(parameter.GetType());
	}
	return types;
}

template <typename T>
auto GetArgumentTypes(const T &fn, int) -> decltype(ArgumentTypesOf(*fn, 0)) {
	return ArgumentTypesOf(*fn, 0);
}

template <typename T>
auto GetArgumentTypes(const T &fn, long) -> decltype(ArgumentTypesOf(fn, 0)) {
	return ArgumentTypesOf(fn, 0);
}

//! Give a function's POSITIONAL parameters their documented names, where the DuckDB line
//! reads them from the signature (#176).
//!
//!   v1.5.x   duckdb_functions() takes positional names from FunctionDescription's
//!            parameter_names. There is no signature to name, so nothing is done.
//!   v2.0     duckdb_functions() takes every name from the signature
//!            (FunctionParameter::GetName) and falls back to the description's names
//!            only when the two counts differ. They never differ, so a parameter declared
//!            by type alone kept its auto-name: is_syntax_only showed [col0], parse_ast
//!            [col0, col1, context, ...] (measured on v2.0.1).
//!
//! Only parameters a caller can pass by position are named, in order. "*args", "**kwargs"
//! and keyword-only parameters keep their names; kwargs (named_parameter_compat.hpp)
//! were already named. A side effect on v2.0, as for DuckDB's own functions: a named
//! positional parameter also accepts its name at the call, as in parse_ast(code := ...).
//! v2.0 refuses to register a function whose positional name equals one of its option
//! names, so such a clash fails at LOAD, not quietly.
//!
//! As with ArgumentTypesOf, there is no catch-all: the v1.5 overload requires the
//! `arguments` member, so a DuckDB with neither shape fails to compile here.
template <typename F>
auto NameSignatureParameters(F &fn, const vector<string> &names, int)
    -> decltype(fn.GetSignature().GetParameter(0).SetName(Identifier(string())), void()) {
	auto &signature = fn.GetSignature();
	idx_t name_idx = 0;
	for (idx_t i = 0; i < signature.GetParameterCount() && name_idx < names.size(); i++) {
		auto &parameter = signature.GetParameter(i);
		if (parameter.IsVariadic() || !parameter.AcceptsPosition()) {
			continue;
		}
		parameter.SetName(Identifier(names[name_idx++]));
	}
}

//! `long`, so where a function has both shapes the signature overload (`int`) wins.
template <typename F>
auto NameSignatureParameters(F &fn, const vector<string> &, long) -> decltype(fn.arguments, void()) {
}

//! v2.0 set elements are shared and immutable (FunctionSet::ApplyToFunctions copies to
//! change one), so name a copy and put it in the element's place.
template <typename T, bool SAFE>
void NameSignatureParameters(shared_ptr<const T, SAFE> &fn, const vector<string> &names, long) {
	auto named = make_shared_ptr<T>(*fn);
	NameSignatureParameters(*named, names, 0);
	fn = std::move(named);
}

inline void RegisterDocumentedScalarFunction(ExtensionLoader &loader, ScalarFunction func, const string &description,
                                             const vector<string> &parameter_names = {},
                                             const vector<string> &examples = {},
                                             const vector<string> &categories = {"sitting_duck"}) {
	FunctionDescription desc;
	desc.description = description;
	desc.parameter_types = GetArgumentTypes(func, 0);
	desc.parameter_names = parameter_names;
	desc.examples = examples;
	desc.categories = categories;

	NameSignatureParameters(func, parameter_names, 0);

	CreateScalarFunctionInfo info(std::move(func));
	info.on_conflict = OnCreateConflict::ALTER_ON_CONFLICT;
	info.descriptions.push_back(std::move(desc));
	loader.RegisterFunction(std::move(info));
}

inline void RegisterDocumentedScalarFunctionSet(ExtensionLoader &loader, ScalarFunctionSet set,
                                                const string &description,
                                                const vector<vector<string>> &parameter_names_list = {{}},
                                                const vector<string> &examples = {},
                                                const vector<string> &categories = {"sitting_duck"}) {
	vector<FunctionDescription> descriptions;
	for (idx_t i = 0; i < set.functions.size(); i++) {
		FunctionDescription desc;
		desc.description = description;
		desc.parameter_types = GetArgumentTypes(set.functions[i], 0);
		if (i < parameter_names_list.size()) {
			desc.parameter_names = parameter_names_list[i];
		} else if (!parameter_names_list.empty()) {
			desc.parameter_names = parameter_names_list[0];
		}
		desc.examples = examples;
		desc.categories = categories;
		NameSignatureParameters(set.functions[i], desc.parameter_names, 0);
		descriptions.push_back(std::move(desc));
	}
	CreateScalarFunctionInfo info(std::move(set));
	info.on_conflict = OnCreateConflict::ALTER_ON_CONFLICT;
	info.descriptions = std::move(descriptions);
	loader.RegisterFunction(std::move(info));
}

inline void RegisterDocumentedTableFunction(ExtensionLoader &loader, TableFunction func, const string &description,
                                            const vector<string> &parameter_names = {},
                                            const vector<string> &examples = {},
                                            const vector<string> &categories = {"sitting_duck"}) {
	FunctionDescription desc;
	desc.description = description;
	desc.parameter_types = GetArgumentTypes(func, 0);
	desc.parameter_names = parameter_names;
	desc.examples = examples;
	desc.categories = categories;
	NameSignatureParameters(func, parameter_names, 0);

	CreateTableFunctionInfo info(std::move(func));
	info.on_conflict = OnCreateConflict::ALTER_ON_CONFLICT;
	info.descriptions.push_back(std::move(desc));
	loader.RegisterFunction(std::move(info));
}

inline void RegisterDocumentedTableFunctionSet(ExtensionLoader &loader, TableFunctionSet set, const string &description,
                                               const vector<vector<string>> &parameter_names_list = {{}},
                                               const vector<string> &examples = {},
                                               const vector<string> &categories = {"sitting_duck"}) {
	vector<FunctionDescription> descriptions;
	for (idx_t i = 0; i < set.functions.size(); i++) {
		FunctionDescription desc;
		desc.description = description;
		desc.parameter_types = GetArgumentTypes(set.functions[i], 0);
		if (i < parameter_names_list.size()) {
			desc.parameter_names = parameter_names_list[i];
		} else if (!parameter_names_list.empty()) {
			desc.parameter_names = parameter_names_list[0];
		}
		desc.examples = examples;
		desc.categories = categories;
		NameSignatureParameters(set.functions[i], desc.parameter_names, 0);
		descriptions.push_back(std::move(desc));
	}
	CreateTableFunctionInfo info(std::move(set));
	info.on_conflict = OnCreateConflict::ALTER_ON_CONFLICT;
	info.descriptions = std::move(descriptions);
	loader.RegisterFunction(std::move(info));
}

} // namespace duckdb
