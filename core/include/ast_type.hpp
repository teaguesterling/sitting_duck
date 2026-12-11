#pragma once

#include "duckdb.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"
#include "duckdb/common/types/value.hpp"
#include "tree_sitter/api.h"
#include <memory>
#include <vector>
#include <unordered_map>

namespace duckdb {

// NOTE (#196): `ASTKind` and `ASTFlagValues` used to live here -- a SECOND,
// contradictory encoding of the semantic taxonomy. ASTKind numbered Data &
// Structure at 00xx and Computation at 01xx; semantic_types.hpp (which the
// taxonomy spec generates and ast_type_map() publishes) numbers META_EXTERNAL
// 00, DATA_STRUCTURE 01, CONTROL_EFFECTS 10, COMPUTATION 11. ASTFlagValues put
// IS_PUBLIC at bit 1, where ASTNodeFlags has half of the 2-bit NAME_ROLE.
//
// Both were dead: ASTFlagValues had zero references anywhere, and ASTKind's
// only users were two translation units the build does not compile plus one
// never-called function. Deleted rather than reconciled. The taxonomy lives in
// spec/taxonomy/taxonomy.yaml -> semantic_types.hpp and node_config.hpp.

// Extraction Level Enums for Structured Extraction
enum class ContextLevel : uint8_t {
	NONE = 0,        // No semantic analysis (raw tree only)
	NODE_TYPES_ONLY, // + semantic_type, universal_flags, arity_bin
	NORMALIZED,      // + name extraction (requires node_types_only)
	NATIVE           // + language-specific signatures (requires normalized)
};

enum class SourceLevel : uint8_t {
	NONE = 0,   // No source location info
	PATH,       // + file_path, language
	LINES_ONLY, // + start_line, end_line (no path duplication)
	LINES,      // + file_path, language, start_line, end_line
	FULL        // + file_path, language, start_line, end_line, start_column, end_column,
	            //   start_byte, end_byte
};

enum class StructureLevel : uint8_t {
	NONE = 0, // No tree structure info
	MINIMAL,  // + parent_id, depth, sibling_index (O(1) fields)
	FULL      // + children_count, descendant_count (O(child_count) fields)
};

enum class PeekLevel : uint8_t {
	NONE = 0, // No source preview
	SMART,    // Adaptive preview based on node type
	FULL,     // Complete source text for node
	CUSTOM    // Fixed character limit (specified separately)
};

// Organized Field Groups for Structured Extraction
struct SourceLocation {
	string file_path;      // Available if source >= PATH
	string language;       // Available if source >= PATH
	uint32_t start_line;   // Available if source >= LINES_ONLY
	uint32_t end_line;     // Available if source >= LINES_ONLY
	uint32_t start_column; // Available if source >= FULL
	uint32_t end_column;   // Available if source >= FULL

	// Default constructor
	SourceLocation() : start_line(0), end_line(0), start_column(0), end_column(0) {
	}
};

struct TreeStructure {
	int64_t parent_id;         // Available if structure >= MINIMAL (O(1))
	uint32_t depth;            // Available if structure >= MINIMAL (O(1))
	int32_t sibling_index;     // Available if structure >= MINIMAL (O(1))
	uint32_t children_count;   // Available if structure >= FULL (O(child_count))
	uint32_t descendant_count; // Available if structure >= FULL (O(child_count))

	// Default constructor
	TreeStructure() : parent_id(-1), depth(0), sibling_index(0), children_count(0), descendant_count(0) {
	}
};

struct NormalizedSemantics {
	uint8_t semantic_type;   // Available if context >= NODE_TYPES_ONLY
	uint8_t universal_flags; // Available if context >= NODE_TYPES_ONLY
	uint8_t arity_bin;       // Available if context >= NODE_TYPES_ONLY

	// Default constructor
	NormalizedSemantics() : semantic_type(0), universal_flags(0), arity_bin(0) {
	}
};

struct ParameterInfo {
	string name;          // Parameter name
	string type;          // Parameter type (empty if not typed)
	string default_value; // Default value (empty if none)
	bool is_optional;     // Whether parameter is optional
	bool is_variadic;     // Whether parameter is variadic (*args, **kwargs, ...rest)
	string annotations;   // JSON for language-specific metadata

	// Constructor
	ParameterInfo(const string &param_name = "", const string &param_type = "", const string &default_val = "",
	              bool optional = false, bool variadic = false, const string &annot = "{}")
	    : name(param_name), type(param_type), default_value(default_val), is_optional(optional), is_variadic(variadic),
	      annotations(annot) {
	}
};

// One segment of a qualified_name path. A qualified_name is a list of these
// segments from outermost scope to innermost, uniquely identifying a definition
// within its file. The first occurrence of each (semantic_type, name) pair in
// a given scope has index=1; subsequent occurrences get 2, 3, etc.
struct QualifiedNameSegment {
	uint8_t semantic_type = 0; // Stored as SEMANTIC_TYPE logical type in columns
	string name;
	int32_t index = 1; // 1-based; explicit even for first occurrences

	QualifiedNameSegment() = default;
	QualifiedNameSegment(uint8_t st, string n, int32_t i) : semantic_type(st), name(std::move(n)), index(i) {
	}
};

struct NativeContext {
	string signature_type;            // Return type (functions) | Variable type | Class type
	vector<ParameterInfo> parameters; // Function/method parameters (empty for non-parameterized)
	vector<string> modifiers;         // ['async', 'public', 'static'] - cross-language standard
	string qualified_name;            // 'MyClass.my_method' (if determinable from AST)
	string annotations;               // JSON for language-specific metadata, decorators, etc.
	string receiver;                  // Call receiver: the object a method is invoked on (#86).
	                                  // e.g. `con.execute(q)` -> 'con'; empty for bare calls / non-calls.

	// Default constructor
	NativeContext() = default;

	// Helper constructor
	NativeContext(const string &sig_type, const vector<ParameterInfo> &params = {}, const vector<string> &mods = {},
	              const string &qual_name = "", const string &annot = "{}")
	    : signature_type(sig_type), parameters(params), modifiers(mods), qualified_name(qual_name), annotations(annot) {
	}
};

struct ContextInfo {
	string name;                              // Available if context >= NORMALIZED
	NormalizedSemantics normalized;           // Available if context >= NODE_TYPES_ONLY
	NativeContext native;                     // Available if context >= NATIVE
	bool native_extraction_attempted = false; // Track if native extraction was attempted

	// Default constructor
	ContextInfo() = default;
};

// Legacy type definitions for backward compatibility
struct ASTTypeInfo {
	string raw;        // Raw parser type (e.g., "binary_expression")
	string normalized; // Normalized type (e.g., "BinaryExpression")
	string kind;       // KIND name (e.g., "COMPUTATION")
};

struct ASTNameInfo {
	string raw;       // Raw identifier text
	string qualified; // Fully qualified name (e.g., "MyClass.myMethod")
};

struct ASTNode {
	// Core Semantic Identity
	uint64_t node_id = 0; // Unique identifier for this node

	// FLATTENED STRUCTURE: Direct fields instead of nested structs
	// Tree structure fields (flat)
	int64_t parent_id = -1;        // Parent node ID
	uint32_t depth = 0;            // Depth from root
	int32_t sibling_index = 0;     // Position among siblings
	uint32_t children_count = 0;   // Number of direct children
	uint32_t descendant_count = 0; // Total descendants (DFS count)

	// Scope tracking: unified struct replacing the old scope_id + scope_stack.
	// - current/function_scope/class_scope/module_scope hold the node_id of the
	//   nearest enclosing scope of that kind (-1 if none). Populated for every
	//   node, so "which function/class/module am I in?" is an O(1) struct-field
	//   read instead of a range join against the full AST.
	// - stack_data is the full chain of (node_id, semantic_type) pairs; like
	//   the old scope_stack it's sparse (only populated for IS_SCOPE nodes).
	//
	// module_scope covers DEFINITION_MODULE, which tags module/namespace
	// definitions uniformly (Python module, C++/C# namespace, Rust mod, etc.).
	// A dedicated DEFINITION_NAMESPACE + separate namespace_scope slot is a
	// future refinement; the shape here is additive.
	//
	// C++ field names use `_scope` suffix to avoid colliding with C++ reserved
	// words (class); the DuckDB STRUCT field names drop the suffix:
	//   scope: STRUCT<current, function, class, module, stack>
	struct ScopeEntry {
		int64_t id;
		uint8_t kind; // semantic_type of the scope-defining node
	};
	struct ScopeInfo {
		int64_t current = -1;
		int64_t function_scope = -1;
		int64_t class_scope = -1;
		int64_t module_scope = -1;
		vector<ScopeEntry> stack_data; // sparse: populated only on IS_SCOPE nodes
		bool has_stack = false;
	};
	ScopeInfo scope;

	// Legacy tree fields (flat) - kept separate for future use
	int64_t node_index = 0;           // Position in depth-first traversal
	int64_t parent_index = -1;        // Parent's position (-1 for root)
	int32_t legacy_sibling_index = 0; // Position among siblings (legacy)
	uint32_t node_depth = 0;          // Depth from root (legacy). uint32 to match `depth` (#212).

	// Legacy file position fields (flat)
	int64_t start_line = 0;
	int64_t end_line = 0;
	uint32_t start_column = 0;
	uint32_t end_column = 0;

	// Legacy subtree fields (flat)
	// These four legacy mirrors are what the row emitters actually write into the
	// UINTEGER output columns, so their width IS the width users see. They were
	// uint8/uint16 and silently wrapped: descendant_count at 65536 nodes, depth at
	// 256 levels, columns at 65536 characters (#212). All UINTEGER on the SQL side.
	uint32_t tree_depth = 0;              // Max depth of subtree rooted here
	uint32_t legacy_children_count = 0;   // Number of children (legacy)
	uint32_t legacy_descendant_count = 0; // Total descendants (legacy)

	// FULLY FLATTENED FIELDS (no nested structs except native context)

	// Source location fields (flattened from SourceLocation)
	string file_path;                 // Source file path
	string language;                  // Programming language
	uint32_t source_start_line = 0;   // Starting line number
	uint32_t source_end_line = 0;     // Ending line number
	uint32_t source_start_column = 0; // Starting column
	uint32_t source_end_column = 0;   // Ending column

	// Absolute byte offsets into the source text, taken straight from
	// tree-sitter: 0-BASED and HALF-OPEN, [source_start_byte, source_end_byte).
	//
	// Deliberately NOT shifted to 1-based like the line/column fields above.
	// The whole point of surfacing them is exact slicing — end - start is the
	// node's length in bytes, with no off-by-one correction — which is the
	// substrate for byte-exact unparse (tracker 048 #2):
	//   write_ast(read_ast(x, source := 'full')) = x
	//
	// Populated only when the extraction config asks for source >= FULL, the
	// same gate start_column / end_column already sit behind. Adapters that do
	// not wrap tree-sitter (the `duckdb` SQL adapter) leave both at 0.
	uint32_t source_start_byte = 0;
	uint32_t source_end_byte = 0;

	// Context fields (flattened from ContextInfo, except native)
	string name_raw;                                      // Raw node name/identifier
	vector<QualifiedNameSegment> name_qualified_segments; // Scope-path segments (outermost → innermost).
	                                                      // Empty means no qualified_name (non-definition or
	                                                      // context level below NORMALIZED).
	bool native_extraction_attempted = false;             // Track native extraction attempts
	NativeContext native;                                 // ONLY remaining nested struct - language-specific data

	// Type fields (flattened from ASTTypeInfo)
	string type_raw;        // Raw parser type name
	string type_normalized; // Normalized type name
	string type_kind;       // Type kind name

	// Content preview
	string peek; // Source code snippet

	// Input marker (#448), set on the parse root only; input_bytes < 0 on every other node.
	int64_t input_bytes = -1;
	bool peek_is_input = false; // full peek, and byte-for-byte equal to the whole input

	// Legacy taxonomy fields (BACKWARD COMPATIBILITY)
	uint8_t semantic_type = 0;   // 8-bit encoding: [ss kk tt ll] where:
	                             // ss = super_kind (2 bits), kk = kind (2 bits)
	                             // tt = super_type (2 bits), ll = language_specific (2 bits)
	uint8_t universal_flags = 0; // is_keyword, is_punctuation, is_builtin, is_public
	uint8_t arity_bin = 0;       // 3-bit Fibonacci-binned complexity

	// Legacy decoded fields for compatibility (computed from semantic_type)
	uint8_t kind = 0;       // Extracted from semantic_type bits 4-7
	uint8_t super_type = 0; // Extracted from semantic_type bits 2-3

	// Default constructor
	ASTNode() = default;

	// Update legacy fields from semantic_type
	void UpdateLegacyFields() {
		kind = (semantic_type & 0x30) >> 4;       // Extract bits 4-5
		super_type = (semantic_type & 0x0C) >> 2; // Extract bits 2-3
	}

	// FULLY FLAT TRANSITION: Make legacy fields computed properties
	// These provide backward compatibility by referencing flat fields
	void UpdateComputedLegacyFields() {
		// Copy from flat source fields to legacy file position fields
		start_line = static_cast<int64_t>(source_start_line);
		end_line = static_cast<int64_t>(source_end_line);
		start_column = source_start_column;
		end_column = source_end_column;

		// Copy from structure fields to flat legacy tree fields
		parent_index = parent_id;
		node_depth = depth;
		legacy_sibling_index = sibling_index;
		node_index = static_cast<int64_t>(node_id);

		// Copy from structure fields to flat legacy subtree fields
		legacy_children_count = children_count;
		legacy_descendant_count = descendant_count;

		// Legacy name and semantic info references flat fields
		// Note: These legacy fields will be removed in a future version
		// (semantic_type, universal_flags, arity_bin are already flat - no copying needed)

		// Update computed taxonomy fields from semantic_type
		UpdateLegacyFields();
	}

	Value ToValue() const;
	static ASTNode FromValue(const Value &value);

	// NOTE (#196): six constexpr decoders (GetKIND, GetUniversalFlags,
	// IsKeyword, IsPunctuation, IsBuiltin, IsPublic) and GenerateSemanticID
	// used to live here, treating node_id as a packed semantic identity.
	// node_id is a sequential depth-first index
	// (`ast_node.node_id = entry.node_index`), so they decoded bits of a
	// counter. All were uncalled. The real predicates are
	// SemanticTypes::IsPunctuation(semantic_type) and the ASTNodeFlags bits.

	static uint8_t BinArityFibonacci(uint32_t count) {
		// Fibonacci sequence binning: 0, 1, 2, 3, 4-5, 6-8, 9-13, 14+
		if (count == 0)
			return 0; // 000
		if (count == 1)
			return 1; // 001
		if (count == 2)
			return 2; // 010
		if (count == 3)
			return 3; // 011
		if (count <= 5)
			return 4; // 100
		if (count <= 8)
			return 5; // 101
		if (count <= 13)
			return 6; // 110
		return 7;     // 111 (14+)
	}

	void UpdateTaxonomyFields();
};

class ASTType {
public:
	ASTType() = default;
	ASTType(const string &file_path, const string &language);
	~ASTType();

	// Disable copy constructor and assignment (tree-sitter tree can't be copied)
	ASTType(const ASTType &) = delete;
	ASTType &operator=(const ASTType &) = delete;

	// Enable move semantics
	ASTType(ASTType &&other) noexcept;
	ASTType &operator=(ASTType &&other) noexcept;

	// Core properties
	const string &GetFilePath() const {
		return file_path;
	}
	const string &GetLanguage() const {
		return language;
	}
	idx_t NodeCount() const {
		return nodes.size();
	}
	const vector<ASTNode> &GetNodes() const {
		return nodes;
	}

	// Tree operations
	void ParseFile(const string &source_code, TSParser *parser);

	// Node access methods
	vector<ASTNode> FindNodes(const string &type) const;
	unique_ptr<ASTNode> GetNodeById(int64_t node_id) const;
	vector<ASTNode> GetChildren(int64_t parent_id) const;
	unique_ptr<ASTNode> GetParent(int64_t node_id) const;
	int32_t MaxDepth() const;

	// Serialization
	string ToJSON() const;
	Value Serialize() const;
	static unique_ptr<ASTType> Deserialize(const Value &value);

	// For building AST during deserialization
	void AddNode(const ASTNode &node) {
		nodes.push_back(node);
	}
	void BuildIndexes();

private:
	string file_path;
	string language;
	vector<ASTNode> nodes;
	unordered_map<int64_t, idx_t> node_id_to_index;
	unordered_map<int64_t, vector<idx_t>> parent_to_children;
	TSTree *tree = nullptr;

	void ClearTree();
};

// DuckDB type registration
void RegisterASTType(DatabaseInstance &db);

} // namespace duckdb
