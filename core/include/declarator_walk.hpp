#pragma once

#include <tree_sitter/api.h>
#include <cstring>

namespace duckdb {

//==============================================================================
// The C/C++ declarator walk
//==============================================================================
//
// #318. One walk, shared by the two places that need it:
//
//   - the native parameter extractor, which has used it since #283
//     (src/include/cpp_native_extractors.hpp), and
//   - the FIND_IN_DECLARATOR name strategy (src/language_adapter.cpp), which
//     had its own shallower search and got `int` for the name of
//     `int (*fp_ret(int a))(char)`.
//
// It lives in its own header because of layering, not taste:
// src/language_adapter.cpp includes only adapter-level headers, and
// cpp_native_extractors.hpp is included by exactly one file. Neither can
// include the other, so the walk needs a home both may reach.
//
// WHY THE WALK IS EXACT. The grammar bounds it. pointer_declarator,
// array_declarator, function_declarator and init_declarator each carry a
// `declarator` FIELD, and a function_declarator's own parameter list is a
// SEPARATE `parameters` field. So following the field can never descend into a
// function pointer's parameters and mistake one of those for the name.
// reference_declarator, parenthesized_declarator and variadic_declarator have
// no fields at all; their declarator is the single named child.
//
// Returns a null node for an abstract declarator, such as the `int*` in
// `void f(int*)`, which has no name to find.
//
// #460. A typedef is the one declarator whose id is a `type_identifier`:
// `typedef int (*op_t)(int, int);` binds `op_t`. A caller that walks a
// type_definition passes accept_type_identifier; every other caller keeps the
// old answer, which is null there.
inline TSNode FindDeclaratorIdNode(TSNode declarator, bool accept_type_identifier = false) {
	TSNode current = declarator;
	// The chain is a few links long in real code. The guard is only here so
	// that a malformed tree cannot spin.
	for (uint32_t guard = 0; guard < 32; guard++) {
		if (ts_node_is_null(current)) {
			break;
		}
		const char *node_type = ts_node_type(current);
		if (!node_type) {
			break;
		}
		if (std::strcmp(node_type, "identifier") == 0 || std::strcmp(node_type, "field_identifier") == 0) {
			return current;
		}
		if (accept_type_identifier && std::strcmp(node_type, "type_identifier") == 0) {
			return current;
		}
		if (std::strcmp(node_type, "pointer_declarator") == 0 || std::strcmp(node_type, "array_declarator") == 0 ||
		    std::strcmp(node_type, "function_declarator") == 0 || std::strcmp(node_type, "init_declarator") == 0) {
			current = ts_node_child_by_field_name(current, "declarator", 10);
			continue;
		}
		if (std::strcmp(node_type, "reference_declarator") == 0 ||
		    std::strcmp(node_type, "parenthesized_declarator") == 0 ||
		    std::strcmp(node_type, "variadic_declarator") == 0) {
			current = ts_node_named_child(current, 0);
			continue;
		}
		break;
	}
	TSNode none = {};
	return none;
}

// #387. The declarator inside a parenthesized_declarator.
//
// The grammar is `'(' optional(ms_call_modifier) declarator ')'`, so in
// `int (__cdecl *fp(int a))(char)` the FIRST named child is the modifier, and
// a walk that takes named child 0 stops there. A comment, an extra, can also
// sit inside the parentheses. Skip both. Returns a null node when no other
// named child exists.
inline TSNode ParenthesizedDeclaratorInner(TSNode parenthesized) {
	uint32_t count = ts_node_named_child_count(parenthesized);
	for (uint32_t i = 0; i < count; i++) {
		TSNode child = ts_node_named_child(parenthesized, i);
		const char *child_type = ts_node_type(child);
		if (child_type && std::strcmp(child_type, "ms_call_modifier") != 0 &&
		    std::strcmp(child_type, "comment") != 0) {
			return child;
		}
	}
	TSNode none = {};
	return none;
}

// #387. tree-sitter-cpp parses a member pointer on a declarator path,
// `int (S::*mp(int a))(char)`, as
//
//     parenthesized_declarator
//       qualified_identifier              S::*mp(int a)
//         name: pointer_type_declarator   *mp(int a)
//           declarator: function_declarator  mp(int a)
//
// A walk crosses it by following the qualified_identifier's `name` field, and
// then treats pointer_type_declarator as a pointer. Any other `name`, such as
// the identifier of `A::f`, has no link rule and ends the walk as before.

// #360. The function_declarator that belongs to a function_definition: the
// one that holds the function's OWN name and parameters.
//
// It is not always the definition's direct child. `int *make(int n)` puts a
// pointer_declarator between them, and `int &ref()` a reference_declarator.
// A function returning a function pointer, `int (*fp(int a))(char)`, has TWO
// function_declarators on the path: the outer one holds `(char)`, the
// parameters of the RETURNED pointer. So the walk follows the same links as
// FindDeclaratorIdNode and returns the LAST function_declarator before the
// declarator-id, which is the one nearest the name.
//
// The walk stops at a node it has no link rule for (`A::f` is a
// qualified_identifier, `~A` a destructor_name). The last function_declarator
// seen is still the answer there. Returns a null node when there is none.
inline TSNode FindFunctionDeclaratorNode(TSNode definition) {
	TSNode found = {};
	TSNode current = ts_node_child_by_field_name(definition, "declarator", 10);
	for (uint32_t guard = 0; guard < 32; guard++) {
		if (ts_node_is_null(current)) {
			break;
		}
		const char *node_type = ts_node_type(current);
		if (!node_type) {
			break;
		}
		if (std::strcmp(node_type, "function_declarator") == 0) {
			found = current;
			current = ts_node_child_by_field_name(current, "declarator", 10);
			continue;
		}
		if (std::strcmp(node_type, "pointer_declarator") == 0 ||
		    std::strcmp(node_type, "pointer_type_declarator") == 0 ||
		    std::strcmp(node_type, "array_declarator") == 0) {
			current = ts_node_child_by_field_name(current, "declarator", 10);
			continue;
		}
		if (std::strcmp(node_type, "qualified_identifier") == 0) {
			current = ts_node_child_by_field_name(current, "name", 4);
			continue;
		}
		if (std::strcmp(node_type, "reference_declarator") == 0) {
			current = ts_node_named_child(current, 0);
			continue;
		}
		if (std::strcmp(node_type, "parenthesized_declarator") == 0) {
			current = ParenthesizedDeclaratorInner(current);
			continue;
		}
		break;
	}
	return found;
}

// #324. The function_declarator whose `parameters` a function_declarator row
// should report: the declarator nearest the name, but reached only THROUGH a
// pointer_declarator or reference_declarator.
//
//   int (*fp(int a))(char)       outer -> ( -> * -> fp(int a)    walk: `a`
//   static void FN(Init)(int n)  outer -> FN(Init)               no walk: `n`
//
// A function_declarator directly inside another one, with only parentheses
// between them, would declare a function returning a function, which C and
// C++ forbid. So that shape is always a macro-named declarator, `NAME(x)`, and
// the outer list is the declared function's own. FindFunctionDeclaratorNode
// does not make this distinction; it serves function_definition (#360).
//
// Accepted regression (#387 item 1, decided): a macro-named declarator behind
// a pointer, `int (*MBEDTLS_PRIVATE(modp))(mbedtls_mpi *)`, has the same
// syntax as a function returning a function pointer with one unnamed
// parameter, `int (*f(T))(char)`, so the walk takes it. A .h header read as
// cpp then reports [modp] for a macro-wrapped member; before #324 it reported
// [mbedtls_mpi *] (5 rows in mbedtls). The C extractor does not use this walk.
// Pinned in test/sql/bugs/324_cpp_returned_function_parameters.test.
//
// Returns `declarator` itself when no nested function_declarator qualifies.
inline TSNode FindReturnedPointerOwnerDeclarator(TSNode declarator) {
	TSNode found = declarator;
	bool through_pointer = false;
	TSNode current = ts_node_child_by_field_name(declarator, "declarator", 10);
	for (uint32_t guard = 0; guard < 32; guard++) {
		if (ts_node_is_null(current)) {
			break;
		}
		const char *node_type = ts_node_type(current);
		if (!node_type) {
			break;
		}
		if (std::strcmp(node_type, "function_declarator") == 0) {
			if (!through_pointer) {
				break;
			}
			found = current;
			through_pointer = false;
			current = ts_node_child_by_field_name(current, "declarator", 10);
			continue;
		}
		if (std::strcmp(node_type, "pointer_declarator") == 0 ||
		    std::strcmp(node_type, "pointer_type_declarator") == 0) {
			through_pointer = true;
			current = ts_node_child_by_field_name(current, "declarator", 10);
			continue;
		}
		if (std::strcmp(node_type, "array_declarator") == 0) {
			current = ts_node_child_by_field_name(current, "declarator", 10);
			continue;
		}
		if (std::strcmp(node_type, "qualified_identifier") == 0) {
			current = ts_node_child_by_field_name(current, "name", 4);
			continue;
		}
		if (std::strcmp(node_type, "reference_declarator") == 0) {
			through_pointer = true;
			current = ts_node_named_child(current, 0);
			continue;
		}
		if (std::strcmp(node_type, "parenthesized_declarator") == 0) {
			current = ParenthesizedDeclaratorInner(current);
			continue;
		}
		break;
	}
	return found;
}

// #318. The node types whose name IS the declarator-id, so that an ABSENT
// declarator means the node has no name rather than "look somewhere else".
//
// This exists because of a measured trap. `void f(int = x)` parses as
// `optional_parameter_declaration(primitive_type, "=", identifier x)` with no
// declarator field at all. A caller that falls back to a generic
// identifier search when the walk returns null would then report `x` -- the
// DEFAULT VALUE as the name, which is the exact defect #318 is fixing. For
// these node types the walk's null answer is authoritative and the fallback
// must be skipped.
//
// A function_definition is deliberately NOT here: for C and C++ its name is a
// declarator-id too, but a null walk there should still reach the old search,
// because other languages share the same strategy.
inline bool DeclaratorIdIsTheWholeName(const char *node_type) {
	if (!node_type) {
		return false;
	}
	return std::strcmp(node_type, "parameter_declaration") == 0 ||
	       std::strcmp(node_type, "optional_parameter_declaration") == 0 ||
	       std::strcmp(node_type, "variadic_parameter_declaration") == 0;
}

} // namespace duckdb
