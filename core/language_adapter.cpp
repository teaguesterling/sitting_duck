#include "language_adapter.hpp"
#include "declarator_walk.hpp"
#include "semantic_types.hpp"
#include "ast_file_utils.hpp"
#include "ast_type.hpp" // For ASTResult definition
#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"
#include "duckdb/common/helper.hpp"
#include <cstring>
#include <functional>

namespace duckdb {

//==============================================================================
// Base LanguageAdapter implementation
//==============================================================================

LanguageAdapter::~LanguageAdapter() {
	// Smart pointer handles cleanup automatically
}

string LanguageAdapter::ExtractNodeText(TSNode node, const string &content) const {
	uint32_t start_byte = ts_node_start_byte(node);
	uint32_t end_byte = ts_node_end_byte(node);

	if (start_byte >= content.size() || end_byte > content.size() || start_byte >= end_byte) {
		return "";
	}

	return content.substr(start_byte, end_byte - start_byte);
}

string LanguageAdapter::FindChildByType(TSNode node, const string &content, const string &child_type) const {
	uint32_t child_count = ts_node_child_count(node);
	for (uint32_t i = 0; i < child_count; i++) {
		TSNode child = ts_node_child(node, i);
		const char *type = ts_node_type(child);
		if (child_type == type) {
			return ExtractNodeText(child, content);
		}
	}
	return "";
}

string LanguageAdapter::ExtractQualifiedIdentifierName(TSNode node, const string &content) const {
	// Universal qualified identifier extraction
	// Searches for qualified/scoped identifiers and extracts just the name part

	// Common qualified identifier patterns across languages:
	// - qualified_identifier (C++): ClassName::methodName
	// - scoped_identifier (Java, Rust): package.ClassName.methodName
	// - nested_identifier (TypeScript): module.submodule.functionName

	vector<string> patterns = {
	    "qualified_identifier", "scoped_identifier", "nested_identifier",
	    "property_identifier" // For JS/TS object.method patterns
	};

	// First, search direct children
	for (const string &pattern : patterns) {
		TSNode qualified_node = FindChildByTypeNode(node, pattern);
		if (!ts_node_is_null(qualified_node)) {
			// Found a qualified identifier, now extract the name part
			return ExtractNameFromQualifiedNode(qualified_node, content);
		}
	}

	// If not found directly, search recursively in common containers
	vector<string> container_patterns = {"function_declarator", "method_declarator", "declarator", "class_body",
	                                     "interface_body"};

	for (const string &container : container_patterns) {
		TSNode container_node = FindChildByTypeNode(node, container);
		if (!ts_node_is_null(container_node)) {
			// Recursively search in the container
			string result = ExtractQualifiedIdentifierName(container_node, content);
			if (!result.empty()) {
				return result;
			}
		}
	}

	// Fallback: try regular identifier
	return FindChildByType(node, content, "identifier");
}

TSNode LanguageAdapter::FindChildByTypeNode(TSNode node, const string &child_type) const {
	uint32_t child_count = ts_node_child_count(node);
	for (uint32_t i = 0; i < child_count; i++) {
		TSNode child = ts_node_child(node, i);
		const char *type = ts_node_type(child);
		if (child_type == type) {
			return child;
		}
	}
	return {0}; // Return null node
}

string LanguageAdapter::ExtractNameFromQualifiedNode(TSNode qualified_node, const string &content) const {
	// Extract the final identifier from qualified names like:
	// - ClassName::methodName -> methodName
	// - package.Class.method -> method
	// - module.submodule.func -> func

	uint32_t child_count = ts_node_child_count(qualified_node);

	// Look for the last identifier in the qualified chain
	string last_identifier = "";
	for (uint32_t i = 0; i < child_count; i++) {
		TSNode child = ts_node_child(qualified_node, i);
		const char *child_type = ts_node_type(child);

		if (strcmp(child_type, "identifier") == 0) {
			// Keep track of the last identifier found
			last_identifier = ExtractNodeText(child, content);
		}
	}

	// If we found an identifier, return it; otherwise return the full qualified name
	if (!last_identifier.empty()) {
		return last_identifier;
	}

	// Fallback: return the entire qualified identifier text
	return ExtractNodeText(qualified_node, content);
}

string LanguageAdapter::ExtractNameFromDeclarator(TSNode node, const string &content) const {
	// #318. Try the shared C/C++ declarator walk FIRST. It follows the grammar's
	// own `declarator` fields all the way to the declarator-id, so it is right
	// at every nesting depth -- `const std::string& s`, `int* p`,
	// `int (*fp)(int)`, `int (*fp_ret(int a))(char)` -- where the search below
	// stops one level in and returns the type, the default value, or nothing.
	//
	// It is ADDITIVE, not a replacement. The walk knows only C/C++ declarator
	// node types, so for java's `variable_declarator`, whose name lives in a
	// `name` field, it returns null and the original search below runs
	// unchanged. test/sql/languages/java_refinements.test is the control.
	TSNode declarator_field = ts_node_child_by_field_name(node, "declarator", 10);
	if (!ts_node_is_null(declarator_field)) {
		TSNode walked = FindDeclaratorIdNode(declarator_field);
		if (!ts_node_is_null(walked)) {
			return ExtractNodeText(walked, content);
		}
	}

	// For a parameter node the walk's null answer is AUTHORITATIVE: no
	// declarator means the parameter has no name. Without this, `void f(int = x)`
	// would fall through to the search below, find the default value's own
	// `identifier`, and report `x` as the name -- which is the very defect #318
	// is fixing. Measured: that is what the old FIND_IDENTIFIER strategy did.
	if (DeclaratorIdIsTheWholeName(ts_node_type(node))) {
		return "";
	}

	// Universal declarator extraction
	// Searches for identifiers inside declarator nodes

	// Common declarator patterns across languages:
	// - function_declarator (C/C++): contains function name and parameters
	// - method_declarator (Java): contains method name and parameters
	// - declarator (various): general declaration pattern

	vector<string> declarator_patterns = {
	    "function_declarator",  "method_declarator", "declarator",
	    "procedure_declarator", // Pascal-like languages
	    "init_declarator",      // C++ initializing declarators
	    "variable_declarator"   // Java field/variable declarations
	};

	// Wrapper types that may contain the actual declarator (e.g., for pointer/array return types)
	vector<string> wrapper_patterns = {
	    "pointer_declarator",  // char *func() - function_declarator is inside pointer_declarator
	    "array_declarator",    // int arr[]() - function_declarator is inside array_declarator
	    "reference_declarator" // C++ references
	};

	// Helper lambda to search for declarator and extract name
	auto tryExtractFromDeclarator = [&](TSNode search_node) -> string {
		for (const string &pattern : declarator_patterns) {
			TSNode declarator_node = FindChildByTypeNode(search_node, pattern);
			if (!ts_node_is_null(declarator_node)) {
				// Found a declarator, extract identifier from it
				// First try qualified identifier (for method names like Class::method)
				string result = ExtractQualifiedIdentifierName(declarator_node, content);
				if (!result.empty()) {
					return result;
				}

				// Fallback to simple identifier
				result = FindChildByType(declarator_node, content, "identifier");
				if (!result.empty()) {
					return result;
				}
			}
		}
		return "";
	};

	// First, try to find declarator directly under node
	string result = tryExtractFromDeclarator(node);
	if (!result.empty()) {
		return result;
	}

	// If not found, check inside wrapper types (pointer_declarator, array_declarator)
	// This handles cases like: char *sortedWord(...) where function_declarator is inside pointer_declarator
	// Need to handle nested wrappers like: node **alloc2(...) - pointer_declarator inside pointer_declarator
	for (const string &wrapper : wrapper_patterns) {
		TSNode wrapper_node = FindChildByTypeNode(node, wrapper);
		while (!ts_node_is_null(wrapper_node)) {
			result = tryExtractFromDeclarator(wrapper_node);
			if (!result.empty()) {
				return result;
			}
			// Check for nested wrapper (e.g., pointer_declarator inside pointer_declarator)
			TSNode nested_wrapper = {0};
			for (const string &nested : wrapper_patterns) {
				nested_wrapper = FindChildByTypeNode(wrapper_node, nested);
				if (!ts_node_is_null(nested_wrapper)) {
					break;
				}
			}
			wrapper_node = nested_wrapper;
		}
	}

	// Fallback: try direct identifier search on the original node
	result = FindChildByType(node, content, "identifier");
	if (!result.empty()) {
		return result;
	}

	// Last resort: text-based extraction for malformed AST structures
	return ExtractFunctionNameFromText(node, content);
}

string LanguageAdapter::ExtractFunctionNameFromText(TSNode node, const string &content) const {
	// Text-based extraction for malformed AST structures
	// Handles cases where tree-sitter parsing fails but we can extract from raw text

	string node_text = ExtractNodeText(node, content);
	if (node_text.empty()) {
		return "";
	}

	// Look for function name patterns in C/C++ style:
	// ReturnType ClassName::FunctionName(parameters) {
	// ReturnType FunctionName(parameters) const {

	// Find the position of the opening parenthesis
	size_t paren_pos = node_text.find('(');
	if (paren_pos == string::npos) {
		return ""; // Not a function signature
	}

	// Extract everything before the parenthesis
	string before_paren = node_text.substr(0, paren_pos);

	// Trim whitespace from the end
	while (!before_paren.empty() && isspace(before_paren.back())) {
		before_paren.pop_back();
	}

	if (before_paren.empty()) {
		return "";
	}

	// Find the last identifier before the parenthesis
	// This handles patterns like:
	// - "ReturnType FunctionName" -> "FunctionName"
	// - "ReturnType ClassName::FunctionName" -> "FunctionName"
	// - "const ReturnType& ClassName::FunctionName" -> "FunctionName"

	size_t last_space = before_paren.find_last_of(" \t");
	size_t last_colon = before_paren.find_last_of(':');

	// Find the start position of the function name
	size_t start_pos = 0;
	if (last_colon != string::npos && last_colon > last_space) {
		// Case: ClassName::FunctionName
		start_pos = last_colon + 1;
	} else if (last_space != string::npos) {
		// Case: ReturnType FunctionName
		start_pos = last_space + 1;
	}

	// Extract the function name
	string function_name = before_paren.substr(start_pos);

	// Trim any remaining whitespace
	while (!function_name.empty() && isspace(function_name.front())) {
		function_name.erase(0, 1);
	}
	while (!function_name.empty() && isspace(function_name.back())) {
		function_name.pop_back();
	}

	// Validate that this looks like a valid identifier
	if (function_name.empty() || (!isalpha(function_name[0]) && function_name[0] != '_' && function_name[0] != '~')) {
		return "";
	}

	return function_name;
}

// Is this node type a bare name, as opposed to a compound target?
//
// Used by FIND_IDENTIFIER to decide whether an assignment's `left` field names
// one thing. An `attribute` (`self.path`), a `subscript` (`arr[0]`) or a
// destructuring pattern is NOT a bare name: it has a name INSIDE it, but that
// inner identifier is the receiver, not the thing being defined. Returning it
// is the #273 defect.
//
// The list mirrors the child types FindIdentifierInChildren searches for, so
// the two agree about what counts as a name. Ruby's `instance_variable` and
// `global_variable` are deliberately ABSENT: `@name = name` must report no
// name rather than the right-hand side.
static bool IsSimpleNameNodeType(const string &type) {
	return type == "identifier" || type == "property_identifier" || type == "field_identifier" ||
	       type == "qualified_identifier" || type == "name" || type == "simple_identifier" ||
	       type == "type_identifier" || type == "constant" || type == "variable_name" || type == "word";
}

string LanguageAdapter::FindIdentifierInChildren(TSNode node, const string &content) const {
	// Try common identifier node types across languages
	string result = FindChildByType(node, content, "identifier");
	if (result.empty()) {
		result = FindChildByType(node, content, "property_identifier"); // JS methods
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "field_identifier"); // Go methods
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "qualified_identifier"); // C++
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "name"); // PHP
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "simple_identifier"); // Swift, Kotlin
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "type_identifier"); // Swift types
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "operator"); // Ruby operator methods (def +, def <<, etc.)
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "constant"); // Ruby uppercase method names (def F, def M, etc.)
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "setter"); // Ruby setter methods (def name=)
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "variable_name"); // Bash vars, PHP params/properties
	}
	if (result.empty()) {
		result = FindChildByType(node, content, "word"); // Bash function names
	}
	return result;
}

string LanguageAdapter::FindIdentifierInWrappers(TSNode node, const string &content, int depth) const {
	if (depth <= 0) {
		return "";
	}

	// Known intermediate wrapper types that may contain identifiers at a deeper level.
	// NOTE: "expression" is intentionally generic — it's currently only reached via HCL's
	// object_elem pattern (object_elem -> expression -> variable_expr -> identifier).
	// The depth limit and identifier-type filter constrain what gets matched, but if
	// false positives appear in other languages, consider qualifying it further.
	//
	// THIS LIST IS SHARED BY EVERY LANGUAGE THAT DECLARES FIND_IDENTIFIER -- 24 of the
	// language tables do -- so adding an entry needs its blast radius measured, not
	// assumed. The denominator that matters is NOT the number of languages: this list is
	// consulted by node-type NAME, so a type absent from a grammar can never match, and
	// the descent only follows types that are IN the list.
	//
	// `rest_pattern` was measured both ways before it was added for #320:
	//   * 4 of 30 grammars emit it at all (dart, javascript, typescript, tsx);
	//   * of every node type that can OWN one, exactly one declares find_identifier --
	//     `required_parameter`, in typescript and tsx. The rest declare none, so this
	//     list is never consulted for them;
	//   * the two-hop paths are blocked structurally. javascript's function_declaration
	//     and variable_declarator, typescript's required_parameter and
	//     variable_declarator and dart's pattern_variable_declaration all reach a
	//     rest_pattern two levels down, but only through formal_parameters,
	//     array_pattern, object_pattern or list_pattern -- and none of those is in this
	//     list, so FindIdentifierInWrappers stops before it gets there.
	// Net reach: one node type, two languages.
	//
	// `property_element` was measured the same way: only tree-sitter-php emits it
	// (php and php_only), and its only owner is `property_declaration`, which
	// declares find_identifier. Before it was added every php property was unnamed.
	static const vector<string> wrapper_types = {
	    "variable_declarator",             // JS, C#, TypeScript
	    "rest_pattern",                    // TypeScript/tsx `...c: number[]` (#320)
	    "property_element",                // PHP (inside property_declaration)
	    "variable_list",                   // Lua (inside assignment_statement)
	    "assignment_statement",            // Lua (inside variable_declaration)
	    "init_declarator",                 // C++
	    "initialized_variable_definition", // Dart (inside local_variable_declaration)
	    "expression",                      // HCL (object_elem key expressions)
	    "variable_expr",                   // HCL (inside expression)
	    "constructor_param",               // Dart (inside formal_parameter for this.x)
	    "simple_formal_parameter",         // Dart (inside formal_parameter)
	    "label",                           // Dart (record_field named labels)
	    "constructor_signature",           // Dart (inside declaration)
	    "constant_constructor_signature",  // Dart (inside declaration)
	    "getter_signature",                // Dart (inside declaration)
	    "setter_signature",                // Dart (inside declaration)
	    "function_signature",              // Dart (inside declaration)
	    "operator_signature",              // Dart (inside declaration)
	};

	uint32_t child_count = ts_node_child_count(node);
	for (uint32_t i = 0; i < child_count; i++) {
		TSNode child = ts_node_child(node, i);
		const char *child_type = ts_node_type(child);

		for (const string &wrapper : wrapper_types) {
			if (wrapper == child_type) {
				// Found a wrapper — search for identifier types in its children
				string result = FindIdentifierInChildren(child, content);
				if (!result.empty()) {
					return result;
				}
				// Recurse into the wrapper's children looking for more wrappers
				if (depth > 1) {
					result = FindIdentifierInWrappers(child, content, depth - 1);
					if (!result.empty()) {
						return result;
					}
				}
				break; // Only match one wrapper type per child node
			}
		}
	}
	return "";
}

string LanguageAdapter::ExtractByStrategy(TSNode node, const string &content, ExtractionStrategy strategy) const {
	switch (strategy) {
	case ExtractionStrategy::NONE:
		return "";
	case ExtractionStrategy::NODE_TEXT:
		return ExtractNodeText(node, content);
	case ExtractionStrategy::FIRST_CHILD: {
		uint32_t child_count = ts_node_child_count(node);
		if (child_count > 0) {
			TSNode first_child = ts_node_child(node, 0);
			return ExtractNodeText(first_child, content);
		}
		return "";
	}
	case ExtractionStrategy::FIND_IDENTIFIER: {
		// Where the grammar gives this node a `left` field, the name belongs to
		// the TARGET and nowhere else (tracker/roadmap/v1.18.3-survey.md).
		// Scanning every child instead produces two defects:
		//   #273  `self.path = path` walks past the `attribute` target and
		//         returns `path`, asserting that the right-hand side is DEFINED
		//         here. It is a parameter defined elsewhere and only read.
		//   #277  Go `dx := p.X - other.X` finds nothing, because tree-sitter-go
		//         wraps `left` in an `expression_list`, so no direct `identifier`
		//         child exists.
		// Only nodes that HAVE a `left` field take this path, and measured, all
		// of them are assignment-like, so the rest of FIND_IDENTIFIER's 206 node
		// types are untouched.
		TSNode target = ts_node_child_by_field_name(node, "left", 4);
		if (!ts_node_is_null(target)) {
			// A list target can only be named by a single-valued `name` column
			// when it holds exactly one element. `a, b := 1, 2` binds two names,
			// and reporting the first would be a plausible wrong answer, so it
			// reports none. See the survey's drift note 6.
			const string target_type = ts_node_type(target);
			if (target_type.size() >= 5 && target_type.compare(target_type.size() - 5, 5, "_list") == 0) {
				if (ts_node_named_child_count(target) != 1) {
					return "";
				}
				target = ts_node_named_child(target, 0);
			}
			// A bare name is taken verbatim. An `attribute`, `subscript` or
			// destructuring target is NOT a simple name, so it reports none
			// rather than the first identifier inside it, which would be the
			// receiver (`self` of `self.path`) and not the thing being defined.
			if (IsSimpleNameNodeType(ts_node_type(target))) {
				return ExtractNodeText(target, content);
			}
			return "";
		}
		string result = FindIdentifierInChildren(node, content);
		if (result.empty()) {
			result = FindIdentifierInWrappers(node, content, 2);
		}
		return result;
	}
	case ExtractionStrategy::FIND_PROPERTY:
		return FindChildByType(node, content, "property_identifier");
	case ExtractionStrategy::FIND_QUALIFIED_IDENTIFIER:
		return ExtractQualifiedIdentifierName(node, content);
	case ExtractionStrategy::FIND_IN_DECLARATOR:
		return ExtractNameFromDeclarator(node, content);
	case ExtractionStrategy::FIND_ASSIGNMENT_TARGET: {
		// Universal pattern: find identifier in parent assignment
		// Handles: R (name <- func), JS (const name = func), C++ (auto name = lambda), Python (x = lambda), etc.
		TSNode parent = ts_node_parent(node);
		if (!ts_node_is_null(parent)) {
			string parent_type = ts_node_type(parent);
			// Check for assignment patterns across languages
			if (parent_type == "binary_operator" ||                 // R: name <- function
			    parent_type == "variable_declarator" ||             // JS/TS: const name = function
			    parent_type == "init_declarator" ||                 // C++: auto name = lambda
			    parent_type == "assignment" ||                      // Python: x = lambda
			    parent_type == "named_expression" ||                // Python: (x := lambda)
			    parent_type == "initialized_variable_definition" || // Dart: var name = () => ...
			    parent_type.find("declarator") != string::npos) {   // Other declarator patterns

				// Find identifier among parent's children
				// In most languages (JS, Python, C++) the identifier is the first child,
				// but in Dart initialized_variable_definition the type annotation comes first
				return FindChildByType(parent, content, "identifier");
			}
		}
		return "";
	}
	case ExtractionStrategy::FIND_CALL_TARGET: {
		// Extract method/function name from call expressions
		// Handles: simple calls (print), method calls (obj.method), qualified calls (pkg.func)
		//
		// The callee's node anatomy varies per grammar (issue #88): some grammars
		// put an identifier-like leaf directly under the call node (C, Python,
		// PHP function_call), others wrap the callee in a member-access node
		// whose method name may itself be nested one level deeper (Kotlin/Swift
		// navigation_suffix). The type sets below cover all registered grammars;
		// keeping them uniform here is what makes `.call#name` selectors work
		// identically across languages.
		if (ts_node_child_count(node) == 0) {
			return "";
		}

		TSNode first_child = ts_node_child(node, 0);
		if (ts_node_is_null(first_child)) {
			return "";
		}

		// Identifier-like leaf types that can carry a callee name:
		//   identifier            — most grammars
		//   property_identifier   — JS/TS member access
		//   field_identifier      — C++/Rust member access
		//   simple_identifier     — Kotlin, Swift
		//   name                  — PHP
		auto is_callee_identifier = [](const string &t) {
			return t == "identifier" || t == "property_identifier" || t == "field_identifier" ||
			       t == "simple_identifier" || t == "name";
		};
		// Argument containers: sibling scans must stop here so we never mistake
		// an argument for the callee.
		auto is_argument_container = [](const string &t) {
			return t == "argument_list" || t == "arguments" || t == "call_suffix" || t == "value_arguments";
		};
		// Constructor callee anatomy (issue #209). A `new T(...)` /
		// `: Base(n)` call names a TYPE, so its callee leaf is a type-name
		// node rather than an identifier node, and it is frequently wrapped:
		//   java   object_creation_expression -> type_identifier
		//                                     -> generic_type > type_identifier
		//                                     -> generic_type > scoped_type_identifier > type_identifier
		//   kotlin constructor_invocation     -> user_type > type_identifier
		// These stay OUT of is_callee_identifier on purpose and are only
		// consulted by the new-expression fallback at the end of this case:
		// the simple-call and member-call paths scan SIBLINGS, where a type
		// node must never be allowed to outrank the real callee.
		auto is_constructor_type_name = [](const string &t) {
			return t == "type_identifier" || t == "constructor_name";
		};
		auto is_type_name_wrapper = [](const string &t) {
			return t == "generic_type" || t == "scoped_type_identifier" || t == "user_type" || t == "simple_user_type";
		};
		// Rightmost identifier-like descendant of n, preferring later children
		// (the method name in a member chain is the last leaf: obj.a().b -> b).
		// Never descends into argument containers. Depth-bounded for safety.
		std::function<string(TSNode, int)> find_rightmost_identifier = [&](TSNode n, int depth) -> string {
			if (depth > 6) {
				return "";
			}
			uint32_t cc = ts_node_child_count(n);
			for (int i = static_cast<int>(cc) - 1; i >= 0; i--) {
				TSNode c = ts_node_child(n, static_cast<uint32_t>(i));
				string ct = ts_node_type(c);
				if (is_callee_identifier(ct)) {
					return ExtractNodeText(c, content);
				}
				// #158. A template argument is never the callee: `twice<N>(2)`
				// calls twice, and `b.get<N>()` calls get.
				if (is_argument_container(ct) || ct == "template_argument_list") {
					continue;
				}
				string r = find_rightmost_identifier(c, depth + 1);
				if (!r.empty()) {
					return r;
				}
			}
			return "";
		};
		// Rightmost type-name leaf under a constructor's type expression.
		// `type_arguments` is skipped so `new Map<String, Integer>()` cannot be
		// named after a type argument, and the rightmost-first walk makes
		// `new a.b.C()` name C rather than a.
		std::function<string(TSNode, int)> find_constructor_type_name = [&](TSNode n, int depth) -> string {
			if (depth > 6) {
				return "";
			}
			uint32_t cc = ts_node_child_count(n);
			for (int i = static_cast<int>(cc) - 1; i >= 0; i--) {
				TSNode c = ts_node_child(n, static_cast<uint32_t>(i));
				string ct = ts_node_type(c);
				if (is_argument_container(ct) || ct == "type_arguments") {
					continue;
				}
				if (is_constructor_type_name(ct) || is_callee_identifier(ct)) {
					return ExtractNodeText(c, content);
				}
				string r = find_constructor_type_name(c, depth + 1);
				if (!r.empty()) {
					return r;
				}
			}
			return "";
		};

		string first_child_type = ts_node_type(first_child);

		// Simple function call: first child is an identifier-like leaf.
		// But in Java method_invocation (obj.bar()), the first identifier is the
		// object, not the method; in PHP scoped_call_expression (Cls::baz()) the
		// first `name` is the class. Check for a later identifier sibling
		// (before the argument container) which would be the method name.
		if (is_callee_identifier(first_child_type)) {
			uint32_t node_child_count = ts_node_child_count(node);
			for (uint32_t i = 1; i < node_child_count; i++) {
				TSNode sibling = ts_node_child(node, i);
				string sibling_type = ts_node_type(sibling);
				// Stop at argument containers
				if (is_argument_container(sibling_type)) {
					break;
				}
				if (is_callee_identifier(sibling_type)) {
					return ExtractNodeText(sibling, content);
				}
			}
			// No later identifier found — this IS the function name (Python, etc.)
			return ExtractNodeText(first_child, content);
		}

		// Method/member call patterns: find the rightmost identifier (method name)
		// Python: attribute (obj.method), JS/TS: member_expression, C++: field_expression
		// Go: selector_expression, Rust: field_expression, Java: field_access
		// Kotlin/Swift: navigation_expression, C#: member_access_expression
		// Lua: method_index_expression (obj:bar), PHP: variable_name ($obj->bar)
		if (first_child_type == "attribute" || first_child_type == "member_expression" ||
		    first_child_type == "field_expression" || first_child_type == "selector_expression" ||
		    first_child_type == "field_access" || first_child_type == "scoped_identifier" ||
		    first_child_type == "qualified_identifier" || first_child_type == "navigation_expression" ||
		    first_child_type == "member_access_expression" || first_child_type == "method_index_expression" ||
		    first_child_type == "dot_index_expression" || first_child_type == "variable_name" ||
		    first_child_type == "namespace_operator" || first_child_type == "template_function") {
			// C++ `twice<int>(2)` puts a template_function (an identifier and a
			// template_argument_list) in the callee position (#158). Its name is
			// the identifier, which the rightmost-identifier fallback below
			// finds because it skips the template arguments.
			//
			// R `pkg::f()` / `pkg:::f()` is a namespace_operator (lhs, `::` or
			// `:::`, rhs). Like rust's scoped_identifier it names the bare
			// callee, the rightmost identifier: `base::paste` -> paste.
			//
			// Lua dot-form calls (`math.floor(x)`) land here via
			// dot_index_expression, which the colon form's
			// method_index_expression twin already covered (#209). Both resolve
			// through the rightmost-identifier fallback below, so both name the
			// bare callee (`floor`, `render`) — the convention #91 established
			// for every other member call.
			//
			// Java method_invocation has a special structure: the method name is a sibling
			// of field_access, not inside it. E.g., System.out.println():
			//   method_invocation -> field_access("System.out"), ".", identifier("println"), argument_list
			// PHP member_call_expression is the same shape:
			//   member_call_expression -> variable_name("$obj"), "->", name("bar"), arguments
			// Check for an identifier sibling after the first child (the object expression)
			uint32_t node_child_count = ts_node_child_count(node);
			for (uint32_t i = 1; i < node_child_count; i++) {
				TSNode sibling = ts_node_child(node, i);
				string sibling_type = ts_node_type(sibling);
				if (is_argument_container(sibling_type)) {
					break;
				}
				if (is_callee_identifier(sibling_type)) {
					return ExtractNodeText(sibling, content);
				}
			}

			// Fallback: rightmost identifier-like descendant of the first child.
			// Direct children handle Python attribute / JS member_expression;
			// the recursive descent handles Kotlin/Swift navigation_expression,
			// where the method name lives inside a navigation_suffix wrapper.
			string nested = find_rightmost_identifier(first_child, 0);
			if (!nested.empty()) {
				return nested;
			}

			// Fallback: return the full expression text
			return ExtractNodeText(first_child, content);
		}

		// Other patterns (subscript calls, new-expressions, etc.): first
		// identifier-like direct child (e.g. PHP object_creation_expression:
		// `new` keyword, then name("Widget"), then arguments).
		{
			uint32_t node_child_count = ts_node_child_count(node);
			for (uint32_t i = 0; i < node_child_count; i++) {
				TSNode child = ts_node_child(node, i);
				string child_type = ts_node_type(child);
				if (is_argument_container(child_type)) {
					break;
				}
				if (is_callee_identifier(child_type)) {
					return ExtractNodeText(child, content);
				}
				// #209: the constructor shapes PHP's `name` child covered
				// incidentally and java/kotlin did not. java
				// object_creation_expression names a type_identifier (or wraps
				// it in generic_type / scoped_type_identifier); kotlin
				// constructor_invocation wraps it in user_type.
				if (is_constructor_type_name(child_type)) {
					return ExtractNodeText(child, content);
				}
				if (is_type_name_wrapper(child_type)) {
					string type_name = find_constructor_type_name(child, 0);
					if (!type_name.empty()) {
						return type_name;
					}
				}
			}
		}
		return "";
	}
	case ExtractionStrategy::CUSTOM:
		// Will be overridden by specific language adapters
		return "";
	default:
		return "";
	}
}

//==============================================================================
// LanguageAdapterRegistry implementation
//==============================================================================

LanguageAdapterRegistry::LanguageAdapterRegistry() {
	InitializeDefaultAdapters();
}

LanguageAdapterRegistry &LanguageAdapterRegistry::GetInstance() {
	static LanguageAdapterRegistry instance;
	return instance;
}

// Init-time only: called from InitializeDefaultAdapters() during single-threaded
// extension load, before any query runs. It mutates the shared maps without
// taking registry_mutex_ on purpose, since no concurrent access is possible yet.
void LanguageAdapterRegistry::RegisterAdapter(unique_ptr<LanguageAdapter> adapter) {
	if (!adapter) {
		throw InvalidInputException("Cannot register null adapter");
	}

	// Validate ABI compatibility
	ValidateLanguageABI(adapter.get());

	string language = adapter->GetLanguageName();
	vector<string> aliases = adapter->GetAliases();

	// Register all aliases
	for (const auto &alias : aliases) {
		alias_to_language[alias] = language;
	}

	adapters[language] = std::move(adapter);
}

const TSLanguage *LanguageAdapterRegistry::GetTSLanguage(const string &language) const {
	const LanguageAdapter *adapter = GetAdapter(language);
	if (!adapter) {
		return nullptr;
	}

	// Get the TSLanguage from the adapter's parser
	TSParser *parser = adapter->GetParser();
	if (!parser) {
		return nullptr;
	}

	return ts_parser_language(parser);
}

const LanguageAdapter *LanguageAdapterRegistry::GetAdapter(const string &language) const {
	// MEMORY SAFETY FIX: Eliminate persistent adapter caching to prevent state accumulation
	// This function now creates fresh adapters for each call to prevent the segfault
	// caused by cumulative adapter state across multiple parsing operations

	// WARNING: This method should be deprecated in favor of CreateAdapter()
	// for proper memory management. Using pre_created_adapters is preferred.

	lock_guard<mutex> lock(registry_mutex_);

	// Resolve alias to actual language name
	string actual_language = language;
	auto alias_it = alias_to_language.find(language);
	if (alias_it != alias_to_language.end()) {
		actual_language = alias_it->second;
	}

	// Check if we have a factory for this language
	auto factory_it = language_factories.find(actual_language);
	if (factory_it != language_factories.end()) {
		// Create a fresh adapter instance - NO PERSISTENT CACHING
		auto adapter = factory_it->second();

		// Validate ABI compatibility
		ValidateLanguageABI(adapter.get());

		// TEMPORARY: Store adapter in mutable map but clear it periodically to prevent accumulation
		// This is not ideal but maintains API compatibility while fixing the segfault
		auto *adapter_ptr = adapter.get();

		// Clear old entries periodically to prevent unbounded growth
		if (adapters.size() > 10) {
			adapters.clear();
		}

		adapters[actual_language] = std::move(adapter);
		return adapter_ptr;
	}

	return nullptr;
}

unique_ptr<LanguageAdapter> LanguageAdapterRegistry::CreateAdapter(const string &language) const {
	lock_guard<mutex> lock(registry_mutex_);

	// Resolve alias to actual language name
	string actual_language = language;
	auto alias_it = alias_to_language.find(language);
	if (alias_it != alias_to_language.end()) {
		actual_language = alias_it->second;
	}

	// Check if we have a factory for this language
	auto factory_it = language_factories.find(actual_language);
	if (factory_it != language_factories.end()) {
		// Create a fresh adapter instance
		auto adapter = factory_it->second();

		// Validate ABI compatibility
		ValidateLanguageABI(adapter.get());

		return adapter;
	}

	return nullptr;
}

vector<string> LanguageAdapterRegistry::GetSupportedLanguages() const {
	lock_guard<mutex> lock(registry_mutex_);
	vector<string> languages;

	// Include already-created adapters
	for (const auto &pair : adapters) {
		languages.push_back(pair.first);
	}

	// Include factory-registered languages
	for (const auto &pair : language_factories) {
		// Only add if not already in the list
		if (adapters.find(pair.first) == adapters.end()) {
			languages.push_back(pair.first);
		}
	}

	return languages;
}

vector<string> LanguageAdapterRegistry::GetBuiltinLanguages() const {
	lock_guard<mutex> lock(registry_mutex_);
	vector<string> languages;
	// Built-ins are factory-registered under a name that is not also a dynamic
	// registration. Dynamic languages register a factory too (see
	// RegisterDynamicLanguage), so they are filtered out by dynamic_languages.
	for (const auto &pair : language_factories) {
		if (dynamic_languages.find(pair.first) == dynamic_languages.end()) {
			languages.push_back(pair.first);
		}
	}
	return languages;
}

void LanguageAdapterRegistry::RegisterDynamicLanguage(shared_ptr<const DynamicLanguageInfo> info, bool overwrite) {
	D_ASSERT(info && info->language);

	// Built-in extension ownership is compile-time fixed, so it is validated
	// before taking the lock. The lookup lazily snapshots the registry on first
	// use (GetSupportedLanguages, which locks registry_mutex_); running that
	// while already holding the lock would deadlock the non-recursive mutex.
	for (const auto &ext : info->extensions) {
		auto builtin = ASTFileUtils::GetBuiltinLanguageForExtension(ext);
		if (!builtin.empty()) {
			throw InvalidInputException("Extension '%s' is already handled by built-in language '%s'", ext, builtin);
		}
	}

	lock_guard<mutex> lock(registry_mutex_);
	const string &name = info->name;

	// Built-in = registered as a factory or alias but not through this path.
	// This registration-time rejection is the SOLE enforcement of built-in
	// shadowing: the dispatch preludes check dynamic_languages first, so a
	// dynamic entry under a built-in name would actually win if allowed in.
	auto is_builtin_name = [&](const string &candidate) {
		if (language_factories.find(candidate) != language_factories.end() &&
		    dynamic_languages.find(candidate) == dynamic_languages.end()) {
			return true;
		}
		auto alias_it = alias_to_language.find(candidate);
		return alias_it != alias_to_language.end() &&
		       dynamic_languages.find(alias_it->second) == dynamic_languages.end();
	};

	// Every identifier this registration claims (the name and each alias) must
	// be free: not a built-in, not another dynamic language's name, and not
	// another dynamic language's alias. Entries already owned by `name` itself
	// are allowed; that is the overwrite path.
	auto check_identifier = [&](const string &candidate, const char *what) {
		if (is_builtin_name(candidate)) {
			throw InvalidInputException("Cannot register %s '%s': it collides with a built-in language or alias", what,
			                            candidate);
		}
		if (candidate != name && dynamic_languages.find(candidate) != dynamic_languages.end()) {
			throw InvalidInputException("Cannot register %s '%s': it is already registered as a dynamic language", what,
			                            candidate);
		}
		auto alias_it = alias_to_language.find(candidate);
		if (alias_it != alias_to_language.end() && alias_it->second != name) {
			throw InvalidInputException(
			    "Cannot register %s '%s': it is already registered as an alias of dynamic language '%s'", what,
			    candidate, alias_it->second);
		}
	};
	check_identifier(name, "language");
	for (const auto &alias : info->aliases) {
		check_identifier(alias, "alias");
	}

	auto existing_it = dynamic_languages.find(name);
	if (existing_it != dynamic_languages.end() && !overwrite) {
		throw InvalidInputException("Language '%s' is already registered. Use overwrite := true to replace it", name);
	}
	for (const auto &ext : info->extensions) {
		// Built-in collisions were rejected before the lock. Only dynamic
		// extension ownership by a different language remains to check.
		auto ext_it = dynamic_extension_to_language.find(ext);
		if (ext_it != dynamic_extension_to_language.end() && ext_it->second != name) {
			throw InvalidInputException("Extension '%s' is already registered for language '%s'", ext, ext_it->second);
		}
	}

	// All validation passed; mutate. On overwrite, drop the old registration's
	// aliases and extensions first (the new set may differ).
	if (existing_it != dynamic_languages.end()) {
		// The validation above guarantees these entries still map to this
		// language, so they can be erased unconditionally.
		for (const auto &alias : existing_it->second->aliases) {
			alias_to_language.erase(alias);
		}
		for (const auto &ext : existing_it->second->extensions) {
			dynamic_extension_to_language.erase(ext);
		}
	}

	// Register the factory inline: RegisterLanguageFactory would instantiate a
	// temporary adapter and does not lock, so it cannot be reused here.
	language_factories[name] = [info]() -> unique_ptr<LanguageAdapter> {
		return make_uniq<DynamicLanguageAdapter>(info);
	};
	for (const auto &alias : info->aliases) {
		alias_to_language[alias] = name;
	}
	for (const auto &ext : info->extensions) {
		dynamic_extension_to_language[ext] = name;
	}
	dynamic_languages[name] = std::move(info);
}

shared_ptr<const DynamicLanguageInfo> LanguageAdapterRegistry::GetDynamicLanguageInfo(const string &language) const {
	string normalized;
	return ResolveDynamicLanguage(language, normalized);
}

string LanguageAdapterRegistry::FindDynamicLanguageForExtension(const string &extension) const {
	lock_guard<mutex> lock(registry_mutex_);
	auto it = dynamic_extension_to_language.find(extension);
	return it != dynamic_extension_to_language.end() ? it->second : "";
}

void LanguageAdapterRegistry::ValidateLanguageABI(const LanguageAdapter *adapter) const {
	// Test adapter functionality to validate ABI compatibility
	try {
		string language = adapter->GetLanguageName();

		// For DuckDB adapter, test that parsing function can be retrieved
		if (language == "duckdb") {
			// Test that the parsing function is available without calling it
			ParsingFunction parsing_fn = adapter->GetParsingFunction();
			if (!parsing_fn) {
				throw InvalidInputException("DuckDB adapter failed to provide parsing function");
			}
			// Parsing function exists - validation successful
			return;
		}

		// For tree-sitter based adapters, test parser creation
		auto test_adapter = const_cast<LanguageAdapter *>(adapter);
		TSParser *parser = test_adapter->GetParser();
		if (!parser) {
			throw InvalidInputException("Language adapter for '" + language + "' failed to create parser");
		}
	} catch (const Exception &e) {
		throw InvalidInputException("Language adapter for '" + adapter->GetLanguageName() +
		                            "' failed validation: " + e.what());
	}
}

// InitializeDefaultAdapters() is implemented in language_adapter_registry_init.cpp
// to avoid circular dependencies with the adapter implementations

// Init-time only: called from InitializeDefaultAdapters() during single-threaded
// extension load, before any query runs. Like RegisterAdapter, it mutates the
// shared maps without registry_mutex_ on purpose. The runtime register_language()
// path cannot reuse it and instead registers inline under the lock.
void LanguageAdapterRegistry::RegisterLanguageFactory(const string &language, AdapterFactory factory) {
	if (!factory) {
		throw InvalidInputException("Cannot register null factory");
	}

	// Create a temporary adapter to get aliases
	auto temp_adapter = factory();
	if (!temp_adapter) {
		throw InvalidInputException("Factory returned null adapter");
	}

	vector<string> aliases = temp_adapter->GetAliases();

	// Register all aliases
	for (const auto &alias : aliases) {
		alias_to_language[alias] = language;
	}

	// Store the factory
	language_factories[language] = std::move(factory);
}

} // namespace duckdb
