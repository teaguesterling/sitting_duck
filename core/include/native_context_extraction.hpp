#pragma once

#include "duckdb.hpp"
#include "node_config.hpp"
#include "ast_type.hpp" // For ParameterInfo and NativeContext definitions
#include "semantic_types.hpp"
#include <tree_sitter/api.h>
#include <vector>
#include <type_traits>
#include <cstring>

// Language-specific extractors will be included at the END to avoid circular dependencies

namespace duckdb {

// Note: ParameterInfo and NativeContext are now defined in ast_type.hpp

//==============================================================================
// Template-Based Native Context Extraction Framework
//==============================================================================

// Base template for native context extraction - default returns empty context
template <NativeExtractionStrategy Strategy>
struct NativeExtractor {
	static NativeContext Extract(TSNode node, const string &content) {
		return NativeContext(); // Default: no extraction
	}
};

// Specialization for NONE strategy - explicit no-op
template <>
struct NativeExtractor<NativeExtractionStrategy::NONE> {
	static NativeContext Extract(TSNode node, const string &content) {
		return NativeContext(); // Explicitly no extraction
	}
};

//==============================================================================
// Language-Specific Template Specialization Framework
//==============================================================================

// Forward declarations for language-specific extractors
template <NativeExtractionStrategy Strategy>
struct PythonNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct JavaScriptNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct JavaNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct TypeScriptNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct RustNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct CppNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct GoNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct CNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct PHPNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct RubyNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct SwiftNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct KotlinNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct RNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct BashNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct SQLNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct CSSNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct HTMLNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct DartNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct CSharpNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct LuaNativeExtractor;
template <NativeExtractionStrategy Strategy>
struct ZigNativeExtractor;

// Language adapter traits - each adapter defines its extractor type
template <typename AdapterType>
struct NativeExtractionTraits {
	// Default: use generic extractor
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = NativeExtractor<Strategy>;
};

// Forward declare language adapters for traits
class PythonAdapter;
class JavaScriptAdapter;
class TypeScriptAdapter;
class TSXAdapter;
class JavaAdapter;
class CPPAdapter;
class RustAdapter;
class GoAdapter;
class CAdapter;
class PHPAdapter;
class RubyAdapter;
class SwiftAdapter;
class KotlinAdapter;
class CSharpAdapter;
class RAdapter;
class BashAdapter;
class SQLAdapter;
class CSSAdapter;
class HTMLAdapter;
class DartAdapter;
class LuaAdapter;
class GraphQLAdapter;
class ZigAdapter;

// #64: per-adapter "bare name-binding" contexts. A plain identifier is generically a
// NAME_REFERENCE, but in some parent contexts (e.g. a bare parameter — an identifier
// directly in a parameter list) it introduces a name and should be NAME_DEFINITION.
// Such positions have no distinct wrapper node, so the flag cannot come from the .def
// file; the walker consults this per-grammar rule after applying the .def flags.
// Default: the language declares no bare binding contexts.
template <class AdapterType>
inline bool IsBareNameDefinitionParent(const char *parent_type) {
	return false;
}
// Python: an identifier directly inside a parameter list is a parameter definition.
// Typed/default parameters live in their own already-NAME_DEFINITION wrapper nodes, so
// they are unaffected; this only upgrades the bare `def f(self, x)` / `lambda p:` names.
template <>
inline bool IsBareNameDefinitionParent<PythonAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "parameters") == 0 || std::strcmp(parent_type, "lambda_parameters") == 0;
}
// #64 Phase 3 — other list-based languages (bare identifier directly in the param list;
// typed/defaulted params live in their own wrapper nodes, verified not directly in the list).
// JavaScript: formal_parameters. Ruby: method_parameters. Lua: parameters.
template <>
inline bool IsBareNameDefinitionParent<JavaScriptAdapter>(const char *parent_type) {
	// params (formal_parameters) + exception variable (`catch (ex)` — ex is a direct
	// identifier child of catch_clause; the body is a nested block, so no over-match).
	return std::strcmp(parent_type, "formal_parameters") == 0 || std::strcmp(parent_type, "catch_clause") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<RubyAdapter>(const char *parent_type) {
	// params + rescue exception variable (`rescue => ex`, wrapped in exception_variable).
	return std::strcmp(parent_type, "method_parameters") == 0 || std::strcmp(parent_type, "exception_variable") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<LuaAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "parameters") == 0;
}
// TypeScript/C# handle params via the field hook; their exception variable is a plain
// identifier under catch_clause / catch_declaration (the exception TYPE is a non-identifier
// node, and the body is nested), so a parent-type rule is safe and precise here.
template <>
inline bool IsBareNameDefinitionParent<TypeScriptAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "catch_clause") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<CSharpAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "catch_declaration") == 0;
}
// #64 Phase 3 — wrapper-based languages: the param NAME identifier's direct parent is
// the per-param wrapper node. Any default VALUE lives under a different node
// (optional_parameter_declaration, the param list, the function decl,
// optional_formal_parameters), so it is not flagged.
//
// The TYPE is not always a non-identifier node, as this comment once claimed: in go,
// java, dart, c, cpp and rust a plain type is a `type_identifier` directly under the
// wrapper (86 rows in test/data/** before the fix). The walker therefore refuses to
// upgrade any node whose semantic type is TYPE_*, rather than each rule here naming
// the wrapper's type field -- dart's formal_parameter and kotlin's parameter have no
// `type` field to name. See unified_ast_backend_impl.hpp, the #64 block.
// typescript/c#/r are deliberately EXCLUDED here: their default value shares the wrapper
// node with the name, so the plain rule would mis-flag it — those need first-child/field
// precision (deferred, tracker/039).
template <>
inline bool IsBareNameDefinitionParent<CPPAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "parameter_declaration") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<CAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "parameter_declaration") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<GoAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "parameter_declaration") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<RustAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "parameter") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<JavaAdapter>(const char *parent_type) {
	// params (formal_parameter) + exception variable (catch_formal_parameter) — both
	// wrap a single name identifier (the type is a non-identifier node).
	return std::strcmp(parent_type, "formal_parameter") == 0 || std::strcmp(parent_type, "catch_formal_parameter") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<KotlinAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "parameter") == 0;
}
template <>
inline bool IsBareNameDefinitionParent<DartAdapter>(const char *parent_type) {
	return std::strcmp(parent_type, "formal_parameter") == 0;
}

// #131 / #250: per-adapter context refinement of a node's semantic type. A .def
// declaration keys on the type string alone; some grammars reuse one type string
// for two roles that only the parent or a child tells apart. Called right after
// the declaration is applied; returns true if it changed semantic_type/flags.
// Default no-op: only the adapters below specialize it.
template <class AdapterType>
inline bool RefineSemanticTypeByContext(TSNode /*node*/, bool /*is_named*/, uint8_t & /*semantic_type*/,
                                        uint8_t & /*flags*/) {
	return false;
}

inline bool HasDirectChildOfType(TSNode node, const char *type) {
	uint32_t count = ts_node_named_child_count(node);
	for (uint32_t i = 0; i < count; i++) {
		if (std::strcmp(ts_node_type(ts_node_named_child(node, i)), type) == 0) {
			return true;
		}
	}
	return false;
}

// Python reuses the anonymous `@` token for the decorator sigil and matrix
// multiply, and `in` for the loop keyword and the membership test. The operator
// declarations stay the default; the non-operator parents are refined here.
template <>
inline bool RefineSemanticTypeByContext<PythonAdapter>(TSNode node, bool is_named, uint8_t &semantic_type,
                                                       uint8_t &flags) {
	if (is_named) {
		return false;
	}
	const char *type = ts_node_type(node);
	const bool is_at = std::strcmp(type, "@") == 0;
	const bool is_in = !is_at && std::strcmp(type, "in") == 0;
	if (!is_at && !is_in) {
		return false;
	}
	TSNode parent = ts_node_parent(node);
	if (ts_node_is_null(parent)) {
		return false;
	}
	const char *parent_type = ts_node_type(parent);
	if (is_at && std::strcmp(parent_type, "decorator") == 0) {
		// As kotlin declares its `@`.
		semantic_type = SemanticTypes::METADATA_ANNOTATION;
		return true;
	}
	if (is_in && (std::strcmp(parent_type, "for_statement") == 0 || std::strcmp(parent_type, "for_in_clause") == 0)) {
		// As #231 declared javascript's `of`.
		semantic_type = SemanticTypes::FLOW_LOOP;
		flags |= ASTNodeFlags::IS_KEYWORD;
		return true;
	}
	return false;
}

// SQL `create_type` is declared an alias (Class::ALIAS). Only the ENUM form,
// `CREATE TYPE x AS ENUM (...)`, is an enum (Class::ENUM, as in the other
// languages); the grammar shows it as a direct `keyword_enum` child. The struct
// and settings forms have no such child and stay aliases.
template <>
inline bool RefineSemanticTypeByContext<SQLAdapter>(TSNode node, bool is_named, uint8_t &semantic_type,
                                                    uint8_t & /*flags*/) {
	if (!is_named || std::strcmp(ts_node_type(node), "create_type") != 0 ||
	    !HasDirectChildOfType(node, "keyword_enum")) {
		return false;
	}
	semantic_type = SemanticTypes::DEFINITION_CLASS | SemanticRefinements::Class::ENUM;
	return true;
}

// Dart has no node spanning a call: `f(x)` is `identifier f` then a sibling
// `selector > argument_part`. A selector that holds an argument_part is the call.
template <>
inline bool RefineSemanticTypeByContext<DartAdapter>(TSNode node, bool is_named, uint8_t &semantic_type,
                                                     uint8_t & /*flags*/) {
	if (!is_named || std::strcmp(ts_node_type(node), "selector") != 0 || !HasDirectChildOfType(node, "argument_part")) {
		return false;
	}
	semantic_type = SemanticTypes::COMPUTATION_CALL;
	return true;
}

// GraphQL `field` covers both `user(id: $id)` and `name`. A field with arguments
// is a resolver call; a field without stays an access.
template <>
inline bool RefineSemanticTypeByContext<GraphQLAdapter>(TSNode node, bool is_named, uint8_t &semantic_type,
                                                        uint8_t & /*flags*/) {
	if (!is_named || std::strcmp(ts_node_type(node), "field") != 0 || !HasDirectChildOfType(node, "arguments")) {
		return false;
	}
	semantic_type = SemanticTypes::COMPUTATION_CALL;
	return true;
}

// #64 Phase 3 — FIELD-precise binding contexts. For languages where a defaulted param's
// VALUE shares the wrapper node with the NAME (so a plain parent-type rule would mis-flag
// the value), key on the tree-sitter FIELD: flag the node only when it is the wrapper's
// name/pattern field. Consulted in addition to IsBareNameDefinitionParent; default no-op
// (only TypeScript/C#/R specialize it — everything else pays nothing).
// ts_node_child_by_field_name returns a null node for an absent field, and
// ts_node_eq(self, null) is false, so this is safe when a param has no default/name field.
template <class AdapterType>
inline bool IsBareNameDefinitionField(TSNode /*self*/, TSNode /*parent*/, const char * /*parent_type*/) {
	return false;
}
// TypeScript: required_parameter/optional_parameter — name is field `pattern` (identifier
// binding) or `name`; the default is field `value` (excluded).
template <>
inline bool IsBareNameDefinitionField<TypeScriptAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	if (std::strcmp(parent_type, "required_parameter") != 0 && std::strcmp(parent_type, "optional_parameter") != 0) {
		return false;
	}
	return ts_node_eq(self, ts_node_child_by_field_name(parent, "pattern", 7)) ||
	       ts_node_eq(self, ts_node_child_by_field_name(parent, "name", 4));
}
// C#: parameter — name is field `name` (the default value is not that field).
template <>
inline bool IsBareNameDefinitionField<CSharpAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	return std::strcmp(parent_type, "parameter") == 0 &&
	       ts_node_eq(self, ts_node_child_by_field_name(parent, "name", 4));
}
// R: parameter — name is field `name`; the default is field `default` (excluded).
template <>
inline bool IsBareNameDefinitionField<RAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	return std::strcmp(parent_type, "parameter") == 0 &&
	       ts_node_eq(self, ts_node_child_by_field_name(parent, "name", 4));
}
// Swift: parameter — the local name is field `name`. The argument LABEL is field
// `external_name` (`by` in `func move(by amount: Int)`, or `_`), and it is a
// simple_identifier directly under the same wrapper, so the parent-type rule this
// replaced flagged the label as a second binding. A caller writes the label; only the
// local name is bound inside the body.
template <>
inline bool IsBareNameDefinitionField<SwiftAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	return std::strcmp(parent_type, "parameter") == 0 &&
	       ts_node_eq(self, ts_node_child_by_field_name(parent, "name", 4));
}

// #64 for-loop targets — the loop variable binds a name; it is a specific field of the
// for/range node (the iterable is a different field, so it stays a reference). Only the
// simple-identifier target is caught; tuple/destructured targets (for a,b in ...) under-
// match. These are the UNAMBIGUOUS binding forms (the target is always a fresh binding).
// Go is intentionally omitted: its range_clause `left` is a definition with `:=` but a
// reassignment with `=`, and the field doesn't distinguish them (would risk a false DEF).
// (These languages also specialize IsBareNameDefinitionParent for parameters; the walker
// consults both, so a language can define parameter and for-target rules independently.)
// #279 python match/case capture patterns. A `case` clause binds the bare names in
// its pattern, and each pattern form wraps the bound name in a different node, so a
// rule naming one form still misses the rest:
//
//   case [first, *rest]      case_pattern > dotted_name > identifier; splat_pattern > identifier
//   case {"a": x, **extra}   the same two, under dict_pattern
//   case Point(kw=0, y=y2)   keyword_pattern > dotted_name > identifier -- the VALUE binds
//   case Point(px, py)       class_pattern > case_pattern > dotted_name > identifier
//   case 1 | 2 as n2         as_pattern > identifier -- the alias
//
// A value pattern READS a name and binds nothing, so it must stay a reference:
// `case Color.RED` is a dotted_name with two segments, and the class name in
// `case Point(...)` is a dotted_name directly under class_pattern. `case _` has no
// identifier child at all, so the wildcard needs no rule of its own.
//
// The mark lands on the identifier, not on the dotted_name that tree-sitter wraps a
// bare capture in. Both carry the same text, so marking both would report one binding
// twice, and every other name binding in this extension is an identifier.
inline bool PythonIsMatchCaptureName(TSNode self, TSNode parent, const char *parent_type) {
	// `*rest` / `**extra`: splat_pattern wraps the identifier directly, and admits
	// nothing else (the attribute/subscript splat targets are list_splat_pattern and
	// dictionary_splat_pattern, which already carry NAME_DEFINITION from the .def).
	if (std::strcmp(parent_type, "splat_pattern") == 0) {
		return true;
	}
	// `case 1 | 2 as n2`: the alias is a bare identifier child of as_pattern, and the
	// matched value beside it is always wrapped in a case_pattern. OUTSIDE a match the
	// same as_pattern node holds `except ValueError as e` and `with open(p) as h`,
	// where the bare identifier is the exception type or the context expression -- a
	// read -- and the bound target is its own as_pattern_target node, already a
	// NAME_DEFINITION. Keying on the grandparent keeps this to match statements.
	// (The grammar's `alias` field admits only as_pattern_target, so it does not
	// select the match form's identifier and cannot be used here.)
	if (std::strcmp(parent_type, "as_pattern") == 0) {
		TSNode as_parent = ts_node_parent(parent);
		return !ts_node_is_null(as_parent) && std::strcmp(ts_node_type(as_parent), "case_pattern") == 0;
	}
	if (std::strcmp(parent_type, "dotted_name") != 0) {
		return false;
	}
	// A bare capture parses as a ONE-segment dotted_name: in pattern position `case NAME`
	// is ambiguous with the value pattern `case Mod.NAME`, and tree-sitter resolves it
	// toward the dotted form. More than one segment is that value pattern.
	if (ts_node_named_child_count(parent) != 1) {
		return false;
	}
	TSNode pattern_parent = ts_node_parent(parent);
	if (ts_node_is_null(pattern_parent)) {
		return false;
	}
	const char *pattern_parent_type = ts_node_type(pattern_parent);
	// case_pattern covers list/tuple/mapping/class-positional capture position.
	// keyword_pattern covers the VALUE of `y=y2`; the keyword NAME is a bare identifier
	// child of keyword_pattern and never a dotted_name, so it is not reached here.
	return std::strcmp(pattern_parent_type, "case_pattern") == 0 ||
	       std::strcmp(pattern_parent_type, "keyword_pattern") == 0;
}
// #274 the containers a destructuring target nests in. list_splat_pattern and
// dictionary_splat_pattern are deliberately absent: they already carry
// NAME_DEFINITION themselves (python_types.def:357-358), so walking through one
// would report its binding a second time.
inline bool PythonIsPatternContainer(const char *node_type) {
	return std::strcmp(node_type, "pattern_list") == 0 || std::strcmp(node_type, "tuple_pattern") == 0 ||
	       std::strcmp(node_type, "list_pattern") == 0;
}
// #274 destructuring targets. `a, b = 1, 2` binds two names, and one node holds one
// name, so the definition cannot live on the container -- it has to land on each leaf.
// The leaves nest freely, `(c, d), e = (1, 2), 3`, and the whole stack must sit in the
// `left` field: the grammar admits these same container types in `right`, where the
// names are reads rather than bindings.
//
// At least ONE container is required between the name and the assignment. A bare
// `x = 1` puts the identifier directly in `left`, and the `assignment` node already
// carries NAME_DEFINITION under the name `x` (python_types.def:89) -- so a plain
// "is this the left field" test would bind `x` twice.
//
// #289 extends this to for_statement and for_in_clause. They take the same three
// containers in the same `left` field, so `for i, j in xs` and `[u + w for u, w in xs]`
// bind through the identical walk. The direct single-identifier rule below is still
// what handles `for xx in items`, where no container sits between name and loop.
//
// Go's range_clause is deliberately NOT here, for a different reason: `:=` binds and
// `=` reassigns, so the left leaves of a range clause are not unconditionally
// definitions. That needs its own decision (#277), not this walk.
//
// A subscript target, `arr[0], h = 1, 2`, needs no rule: `subscript` is declared with
// flags 0, so the walker never offers it to this hook. Mutating an element binds no
// name, which is the same judgement #273 makes for `arr[0] = 6`.
inline bool PythonIsDestructuringTarget(TSNode self, TSNode parent, const char *parent_type) {
	if (!PythonIsPatternContainer(parent_type)) {
		return false;
	}
	TSNode node = parent;
	// Bounded rather than open: this runs for every NAME_REFERENCE node in the file,
	// and nesting past a handful of levels is not a destructuring target in practice.
	for (int depth = 0; depth < 8; depth++) {
		TSNode up = ts_node_parent(node);
		if (ts_node_is_null(up)) {
			return false;
		}
		const char *up_type = ts_node_type(up);
		if (std::strcmp(up_type, "assignment") == 0 || std::strcmp(up_type, "for_statement") == 0 ||
		    std::strcmp(up_type, "for_in_clause") == 0) {
			return ts_node_eq(node, ts_node_child_by_field_name(up, "left", 4));
		}
		if (!PythonIsPatternContainer(up_type)) {
			return false;
		}
		node = up;
	}
	return false;
}
template <>
inline bool IsBareNameDefinitionField<PythonAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	if (PythonIsMatchCaptureName(self, parent, parent_type)) {
		return true;
	}
	if (PythonIsDestructuringTarget(self, parent, parent_type)) {
		return true;
	}
	if (std::strcmp(parent_type, "for_statement") != 0 && std::strcmp(parent_type, "for_in_clause") != 0) {
		return false;
	}
	return ts_node_eq(self, ts_node_child_by_field_name(parent, "left", 4));
}
template <>
inline bool IsBareNameDefinitionField<RustAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	return std::strcmp(parent_type, "for_expression") == 0 &&
	       ts_node_eq(self, ts_node_child_by_field_name(parent, "pattern", 7));
}
template <>
inline bool IsBareNameDefinitionField<JavaAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	return std::strcmp(parent_type, "enhanced_for_statement") == 0 &&
	       ts_node_eq(self, ts_node_child_by_field_name(parent, "name", 4));
}

// Specializations for each language adapter
template <>
struct NativeExtractionTraits<PythonAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = PythonNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<JavaScriptAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = JavaScriptNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<TypeScriptAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = TypeScriptNativeExtractor<Strategy>;
};

// TSX extracts exactly as TypeScript does.
template <>
struct NativeExtractionTraits<TSXAdapter> : NativeExtractionTraits<TypeScriptAdapter> {};
template <>
inline bool IsBareNameDefinitionParent<TSXAdapter>(const char *parent_type) {
	return IsBareNameDefinitionParent<TypeScriptAdapter>(parent_type);
}
template <>
inline bool IsBareNameDefinitionField<TSXAdapter>(TSNode self, TSNode parent, const char *parent_type) {
	return IsBareNameDefinitionField<TypeScriptAdapter>(self, parent, parent_type);
}

// #360 — a function's declarator is a constituent of its definition.
//
// cpp_types.def gives both `function_definition` and `function_declarator`
// the semantic type DEFINITION_FUNCTION, and it must: a prototype,
// `int add(int, int);`, is a `declaration` whose only function row IS the
// declarator. So the node type cannot say which declarators are redundant.
// Position can. A declarator is part of a definition when it lies on that
// definition's `declarator` path, through the same links the declarator walk
// follows (declarator_walk.hpp).
//
// EVERY function_declarator on the path is a constituent, not only the one
// nearest the name. `int (*fp(int a))(char) {}` has two: `fp(int a)`, and the
// outer `(char)` of the pointer it returns. Neither is a function of its own.
//
// The walker sets IS_CONSTITUENT, which node_config.hpp already names "a
// function's declarator" as the example of. Default: no language has the shape.
// C does not need it, because c_types.def types function_declarator as
// TYPE_COMPOSITE, so it was never a second function row.
template <class AdapterType>
inline bool IsDeclaratorOfEnclosingFunction(TSNode /*self*/) {
	return false;
}
template <>
inline bool IsDeclaratorOfEnclosingFunction<CPPAdapter>(TSNode self) {
	const char *self_type = ts_node_type(self);
	if (!self_type || std::strcmp(self_type, "function_declarator") != 0) {
		return false;
	}
	TSNode current = self;
	// The path is a few links long in real code. The guard only stops a
	// malformed tree from spinning.
	for (uint32_t guard = 0; guard < 32; guard++) {
		TSNode parent = ts_node_parent(current);
		if (ts_node_is_null(parent)) {
			return false;
		}
		const char *parent_type = ts_node_type(parent);
		if (!parent_type) {
			return false;
		}
		const bool links_by_field = std::strcmp(parent_type, "function_definition") == 0 ||
		                            std::strcmp(parent_type, "function_declarator") == 0 ||
		                            std::strcmp(parent_type, "pointer_declarator") == 0 ||
		                            std::strcmp(parent_type, "array_declarator") == 0;
		const bool links_by_child = std::strcmp(parent_type, "reference_declarator") == 0 ||
		                            std::strcmp(parent_type, "parenthesized_declarator") == 0;
		if (links_by_field) {
			// Only the `declarator` field is on the path. A function_declarator
			// in any other field (a parameter's own declarator sits under a
			// parameter_declaration, so it never gets here) is not this one.
			if (!ts_node_eq(current, ts_node_child_by_field_name(parent, "declarator", 10))) {
				return false;
			}
			if (std::strcmp(parent_type, "function_definition") == 0) {
				return true;
			}
		} else if (!links_by_child) {
			return false;
		}
		current = parent;
	}
	return false;
}

// #314 -- a node whose descendants are inside a function, by its own type.
//
// The walker's usual test is an ancestor that is an IS_SCOPE DEFINITION_FUNCTION
// node. That covers every grammar whose function node CONTAINS its parameters
// and body. Dart's does not: `function_signature` (the name and the parameter
// list) and `function_body` are SIBLINGS under `program`, `class_body`,
// `enum_body` or `extension_body`. So no ancestor of a Dart local or parameter
// is the function that declares it, and both kept IS_EXPORTED where the same
// shape in Python loses it.
//
// So a language may name those nodes itself. Default: none, so no other
// language's answer can move. Dart names its two body forms (the block body,
// and the arrow body of a function expression) and its parameter list, which
// sits under the signature rather than under the body.
template <class AdapterType>
inline bool OpensFunctionScope(const char * /*node_type*/) {
	return false;
}
template <>
inline bool OpensFunctionScope<DartAdapter>(const char *node_type) {
	return std::strcmp(node_type, "function_body") == 0 || std::strcmp(node_type, "function_expression_body") == 0 ||
	       std::strcmp(node_type, "formal_parameter_list") == 0;
}

template <>
struct NativeExtractionTraits<JavaAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = JavaNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<CPPAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = CppNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<RustAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = RustNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<GoAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = GoNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<CAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = CNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<PHPAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = PHPNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<RubyAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = RubyNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<SwiftAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = SwiftNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<KotlinAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = KotlinNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<RAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = RNativeExtractor<Strategy>;
};

// #220: lua declared five native strategies and had NO specialization here, so
// it silently used the default above -- which returns an empty NativeContext.
// `class LuaAdapter;` was already forward-declared above (and this header
// already carried an IsBareNameDefinitionParent<LuaAdapter> specialization and
// a comment naming lua's `parameters` node), so the adapter was anticipated
// and only this mapping was missing.
template <>
struct NativeExtractionTraits<LuaAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = LuaNativeExtractor<Strategy>;
};

// #322: zig declared no native strategy and had no extractor, so a zig
// function's parameter list was always empty.
template <>
struct NativeExtractionTraits<ZigAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = ZigNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<BashAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = BashNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<SQLAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = SQLNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<CSSAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = CSSNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<HTMLAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = HTMLNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<DartAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = DartNativeExtractor<Strategy>;
};

template <>
struct NativeExtractionTraits<CSharpAdapter> {
	template <NativeExtractionStrategy Strategy>
	using ExtractorType = CSharpNativeExtractor<Strategy>;
};

//==============================================================================
// Main Template Dispatch Function (Zero Virtual Calls)
//==============================================================================

// An enumerator this switch does not name is a build error (#259), not a silent empty context. GCC, clang and
// emscripten take -Wswitch; MSVC reports the same omission as C4062, which is off by default and so is raised
// here. The switch has no `default:` because a default would hide the omission from the compiler.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(error : 4062)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wswitch"
#endif

// Dynamic strategy dispatch function - called from hot loop
template <typename AdapterType>
NativeContext ExtractNativeContextTemplated(TSNode node, const string &content, NativeExtractionStrategy strategy) {
	// Runtime dispatch to language-specific extractors
	// Uses template traits to get the correct extractor type for each language
	switch (strategy) {
	case NativeExtractionStrategy::FUNCTION_WITH_PARAMS:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::FUNCTION_WITH_PARAMS>::Extract(node, content);
	case NativeExtractionStrategy::ASYNC_FUNCTION:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::ASYNC_FUNCTION>::Extract(node, content);
	case NativeExtractionStrategy::CLASS_WITH_METHODS:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::CLASS_WITH_METHODS>::Extract(node, content);
	case NativeExtractionStrategy::VARIABLE_WITH_TYPE:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::VARIABLE_WITH_TYPE>::Extract(node, content);
	case NativeExtractionStrategy::ARROW_FUNCTION:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::ARROW_FUNCTION>::Extract(node, content);
	case NativeExtractionStrategy::CLASS_WITH_INHERITANCE:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::CLASS_WITH_INHERITANCE>::Extract(node, content);
	case NativeExtractionStrategy::FUNCTION_WITH_DECORATORS:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::FUNCTION_WITH_DECORATORS>::Extract(node, content);
	case NativeExtractionStrategy::FUNCTION_CALL:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::FUNCTION_CALL>::Extract(node, content);
	case NativeExtractionStrategy::CONSTRUCTOR_DEFINITION:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<
		    NativeExtractionStrategy::CONSTRUCTOR_DEFINITION>::Extract(node, content);
	case NativeExtractionStrategy::CUSTOM:
		return NativeExtractionTraits<AdapterType>::template ExtractorType<NativeExtractionStrategy::CUSTOM>::Extract(
		    node, content);
	// NONE, and the enumerators the spec lists as `reserved` (spec/abi/module-abi.yaml): no extractor exists
	// for them, so they return the empty context. Naming each one keeps the switch exhaustive.
	case NativeExtractionStrategy::NONE:
	case NativeExtractionStrategy::GENERIC_FUNCTION:
	case NativeExtractionStrategy::METHOD_DEFINITION:
	case NativeExtractionStrategy::INTERFACE_DEFINITION:
	case NativeExtractionStrategy::ENUM_DEFINITION:
	case NativeExtractionStrategy::IMPORT_STATEMENT:
	case NativeExtractionStrategy::EXPORT_STATEMENT:
		return NativeContext();
	}
	// Not reached for a valid enumerator; an out-of-range value from a corrupt table still gets the empty context.
	return NativeContext();
}

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

//==============================================================================
// Helper Functions for Common Extraction Patterns
//==============================================================================

// Helper function to extract text from a specific child by type
string ExtractChildTextByType(TSNode node, const string &content, const string &child_type);

// Helper function to extract all children of a specific type
vector<TSNode> FindChildrenByType(TSNode node, const string &child_type);

// Helper function to extract parameter list from common patterns
vector<ParameterInfo> ExtractParameterList(TSNode params_node, const string &content);

// Helper function to extract modifiers from various patterns
vector<string> ExtractModifiersFromNode(TSNode node, const string &content);

// Ensure a modifier is present in the list (dedup). Prepends if prepend=true.
inline void EnsureModifier(vector<string> &modifiers, const string &mod, bool prepend = false) {
	for (const auto &m : modifiers) {
		if (m == mod)
			return;
	}
	if (prepend) {
		modifiers.insert(modifiers.begin(), mod);
	} else {
		modifiers.push_back(mod);
	}
}

// Contract A: annotations/decorators are always '@'-prefixed in extracted text.
// Split them out of a mixed modifier list into the dedicated `annotations` string
// (joined by ", "), leaving `modifiers` keyword-only. No-op when there are none.
inline void SplitAnnotations(vector<string> &modifiers, string &annotations) {
	vector<string> keyword_only;
	string annots;
	for (const auto &m : modifiers) {
		if (!m.empty() && m[0] == '@') {
			if (!annots.empty()) {
				annots += ", ";
			}
			annots += m;
		} else {
			keyword_only.push_back(m);
		}
	}
	if (!annots.empty()) {
		annotations = annots;
	}
	modifiers = std::move(keyword_only);
}

// Collect '@decorator' text from a declaration node's children and its preceding
// siblings (decorators sit before/inside the declaration in TS/Python-style grammars).
inline vector<string> ExtractDecoratorTexts(TSNode node, const string &content) {
	vector<string> out;
	auto grab = [&](TSNode n) {
		if (string(ts_node_type(n)) == "decorator") {
			uint32_t s = ts_node_start_byte(n);
			uint32_t e = ts_node_end_byte(n);
			if (s < content.size() && e <= content.size() && e > s) {
				out.push_back(content.substr(s, e - s));
			}
		}
	};
	uint32_t child_count = ts_node_child_count(node);
	for (uint32_t i = 0; i < child_count; i++) {
		grab(ts_node_child(node, i));
	}
	// Preceding siblings: only the CONTIGUOUS run of decorators immediately before
	// the node belong to it. A non-decorator sibling (e.g. a prior method) ends the
	// run, so an earlier declaration's decorators don't bleed onto this one.
	TSNode parent = ts_node_parent(node);
	if (!ts_node_is_null(parent)) {
		uint32_t parent_count = ts_node_child_count(parent);
		uint32_t self_idx = parent_count;
		for (uint32_t i = 0; i < parent_count; i++) {
			if (ts_node_eq(ts_node_child(parent, i), node)) {
				self_idx = i;
				break;
			}
		}
		vector<string> preceding;
		for (uint32_t i = self_idx; i-- > 0;) {
			TSNode sib = ts_node_child(parent, i);
			if (string(ts_node_type(sib)) != "decorator") {
				break; // run ends at the first non-decorator
			}
			uint32_t s = ts_node_start_byte(sib);
			uint32_t e = ts_node_end_byte(sib);
			if (s < content.size() && e <= content.size() && e > s) {
				preceding.push_back(content.substr(s, e - s));
			}
		}
		// preceding was collected nearest-first; restore source order
		out.insert(out.end(), preceding.rbegin(), preceding.rend());
	}
	return out;
}

// Helper function to build qualified name from context
string BuildQualifiedName(TSNode node, const string &content, const string &base_name);

// Helper function to extract node text content
string ExtractNodeText(TSNode node, const string &content);

} // namespace duckdb

// Include language-specific extractors AFTER all declarations to prevent circular dependencies
#include "python_native_extractors.hpp"
#include "javascript_native_extractors.hpp"
#include "typescript_native_extractors.hpp"
#include "java_native_extractors.hpp"
#include "cpp_native_extractors.hpp"
#include "rust_native_extractors.hpp"
#include "go_native_extractors.hpp"
#include "c_native_extractors.hpp"
#include "php_native_extractors.hpp"
#include "ruby_native_extractors.hpp"
#include "swift_native_extractors.hpp"
#include "kotlin_native_extractors.hpp"
#include "r_native_extractors.hpp"
#include "bash_native_extractors.hpp"
#include "sql_native_extractors.hpp"
#include "css_native_extractors.hpp"
#include "html_native_extractors.hpp"
#include "dart_native_extractors.hpp"
#include "csharp_native_extractors.hpp"
#include "lua_native_extractors.hpp"
#include "zig_native_extractors.hpp"
