#pragma once

#include "unified_ast_backend.hpp"
#include "native_context_extraction.hpp"
#include "semantic_types.hpp"
// Note: Individual extractor headers are included in native_context_extraction.hpp
#include "duckdb/common/string_util.hpp"
#include "utf8proc_wrapper.hpp"
#include <algorithm>
#include <unordered_map>

namespace duckdb {

// Helper function to detect if a function/method node has a body child
// Used for runtime detection of abstract methods in languages like Java where
// the same node type (method_declaration) is used for both abstract and concrete methods
static bool HasBodyChild(TSNode node) {
	// Common body child types across languages
	static const char *body_types[] = {"block",              // Java, Python, Go, Rust, C#
	                                   "compound_statement", // C, C++, PHP
	                                   "statement_block",    // JavaScript, TypeScript
	                                   "function_body",      // Dart, some languages
	                                   "body",               // Generic
	                                   "body_statement",     // Ruby
	                                   "braced_expression",  // R
	                                   "constructor_body",   // Java constructors
	                                   nullptr};

	uint32_t child_count = ts_node_named_child_count(node);
	for (uint32_t i = 0; i < child_count; i++) {
		TSNode child = ts_node_named_child(node, i);
		const char *child_type = ts_node_type(child);

		// Check against known body types
		for (const char **body_type = body_types; *body_type != nullptr; body_type++) {
			if (strcmp(child_type, *body_type) == 0) {
				return true;
			}
		}
	}
	return false;
}

// Helper function to ensure UTF-8 validity using DuckDB's UTF8 processor
static string SanitizeUTF8(const string &input) {
	if (input.empty()) {
		return input;
	}

	// Check if already valid
	if (Utf8Proc::IsValid(input.c_str(), input.size())) {
		return input;
	}

	// Create mutable char array for MakeValid (following DuckDB pattern)
	std::vector<char> char_array(input.begin(), input.end());
	char_array.push_back('\0');                                      // Null-terminate
	Utf8Proc::MakeValid(&char_array[0], char_array.size() - 1, '?'); // Replace invalid bytes with '?'
	return string(char_array.begin(), char_array.end() - 1);         // Exclude null terminator
}

// Helper: decide whether to prune a node at parse time.
// Returns: 0 = keep, 1 = node prune (re-parent children), 2 = subtree prune (drop everything)
static int ShouldPruneNode(const ASTNode &node, uint32_t ts_child_count, const ExtractionConfig &config,
                           bool inside_function) {
	if (!config.has_prune)
		return 0;

	// Flag-based (syntax)
	if (config.prune_flag_mask && (node.universal_flags & config.prune_flag_mask)) {
		return 1;
	}

	// Semantic type filters (comments, literals, imports, types, punctuation)
	for (auto &f : config.prune_type_filters) {
		if ((node.semantic_type & f.mask) == f.value) {
			return f.subtree ? 2 : 1;
		}
	}

	if (config.prune_unnamed && node.name_raw.empty())
		return 1;
	if (config.prune_leaves && ts_child_count == 0)
		return 1;
	if (config.prune_internal) {
		// An unexported name binding is internal, so it goes. But INSIDE a function
		// body only definitions another file could have imported are dropped --
		// functions and classes. Locals, parameters and destructuring targets are
		// unexported too, and correctly so, since nothing can import them; pruning
		// them deleted the bodies of the functions this policy keeps
		// (tracker/bugs/056: 1246 nodes -> 841, assignment 26 -> 2 on sample_app.py).
		//
		// Both clauses are load-bearing. Without importable_kind a nested function
		// survives and the documented 11 -> 8 breaks. Without !inside_function a
		// private module-level VARIABLE survives, which main pruned.
		if ((node.universal_flags & ASTNodeFlags::BINDS_NAME) && !(node.universal_flags & ASTNodeFlags::IS_EXPORTED)) {
			const uint8_t base = node.semantic_type & 0xFC;
			const bool importable_kind =
			    base == SemanticTypes::DEFINITION_FUNCTION || base == SemanticTypes::DEFINITION_CLASS;
			if (importable_kind || !inside_function) {
				return 2;
			}
		}
	}
	return 0;
}

// Template implementation with ExtractionConfig - eliminates virtual calls
template <typename AdapterType>
ASTResult UnifiedASTBackend::ParseToASTResultTemplated(const AdapterType *adapter, const string &content,
                                                       const string &language, const string &file_path,
                                                       const ExtractionConfig &config) {
	ASTResult result;
	result.source.file_path = file_path;
	result.source.language = language;
	auto start_time = std::chrono::system_clock::now();

	// === RESOURCE CAPS ===
	// Every parse entry point (scalar, table, streaming, parallel) funnels
	// through this function, so the caps are enforced here exactly once.
	// Oversized input is rejected before tree-sitter allocates anything.
	if (config.max_source_bytes > 0 && content.size() > static_cast<size_t>(config.max_source_bytes)) {
		throw InvalidInputException(
		    "Refusing to parse '" + file_path + "': input is " + std::to_string(content.size()) +
		    " bytes, which exceeds max_source_bytes (" + std::to_string(config.max_source_bytes) +
		    "). Raise the limit with max_source_bytes := N or disable it with max_source_bytes := 0");
	}

	// === TREE-SITTER MEMORY PHASE BEGIN ===
	// Parse the content using the adapter's smart pointer wrapper.
	// config.parse_timeout_ms bounds the parse via tree-sitter's progress callback.
	TSTreePtr tree = adapter->ParseContent(content, config.parse_timeout_ms);
	if (!tree) {
		throw InternalException("Failed to parse content");
	}

	// MEMORY SAFETY: All TSNode objects are lightweight references into tree-sitter memory.
	// ALL extracted VALUES must be immediately copied when stored in ASTNode fields.
	// NO TSNode references should escape this function scope.

	// Process tree into ASTNodes using DFS ordering with O(1) descendant counting
	TSNode root = ts_tree_root_node(tree.get());
	uint32_t max_depth = 0;

	struct StackEntry {
		TSNode node;
		int64_t parent_id;
		uint32_t depth;
		int32_t sibling_index;
		bool processed;   // Track if node has been processed
		idx_t node_index; // Index in nodes array for this node
		// Is this node inside a function body? Carried down the traversal
		// instead of being read from scope_node_stack (tracker/bugs/056).
		bool inside_function;
	};

	// Hoist GetNodeConfigs outside the hot loop - huge performance optimization!
	const auto &node_configs = adapter->GetNodeConfigs();
	// And the anonymous-token table (#215), hoisted for the same reason. Empty
	// for every language whose grammar has no colliding type string, which the
	// lookup below checks before touching it.
	const auto &anon_node_configs = adapter->GetAnonNodeConfigs();

	vector<StackEntry> stack;
	stack.push_back({root, -1, 0, 0, false, 0, false});

	// Scope stack for qualified_name: tracks (node_index, segment) pairs. Each
	// segment is a QualifiedNameSegment carrying the semantic type, raw name,
	// and occurrence index of the scope-providing definition.
	vector<pair<idx_t, QualifiedNameSegment>> scope_stack;

	// Parallel stack of per-scope collision counters, keyed on (semantic_type, name).
	// Each frame counts occurrences of each (semantic_type, name) pair for definitions
	// added at that scope. The Nth occurrence (N>=1) gets index=N in its segment.
	// Frame lifetime matches scope_stack: a new empty frame is pushed alongside
	// scope_stack whenever a scope-providing definition is emitted, and popped
	// together. A root frame is always present for module-level definitions, so
	// scope_name_counts.size() is always scope_stack.size() + 1.
	vector<unordered_map<string, int>> scope_name_counts;
	scope_name_counts.push_back({}); // root frame

	// Scope tracking: stack of (node_id, semantic_type) pairs for IS_SCOPE
	// ancestors. Storing the kind alongside the id lets us populate per-kind
	// shortcuts (function / class / module / namespace) on every node without
	// having to re-scan the AST, and also lets us emit a typed scope.stack.
	vector<ASTNode::ScopeEntry> scope_node_stack;

	// Per-parent sibling counter for re-indexing after prune (only allocated when pruning)
	unordered_map<int64_t, int32_t> sibling_counters;

	while (!stack.empty()) {
		// Check if the top entry is processed before copying
		if (!stack.back().processed) {
			// Copy the entry to avoid reference invalidation when stack reallocates
			auto entry = stack.back();
			// First visit - create node and add children
			entry.processed = true;
			// NOTE: node_index assignment is DEFERRED until after prune check.
			// Pruned nodes never get added to result.nodes, so they must not
			// claim an index.

			// Update the stack entry with the processed flag
			stack.back().processed = true;

			// Create ASTNode (properties extracted before prune check)
			ASTNode ast_node;

			// MEMORY SAFETY: Explicit copy of tree-sitter string data
			const char *ts_type = ts_node_type(entry.node); // Points to tree-sitter memory
			ast_node.type_raw = string(ts_type);            // COPY to owned std::string

			// Position information -> NEW STRUCTURED FIELDS
			// Only populate source location fields based on config.source level
			if (config.source >= SourceLevel::PATH) {
				// File path and language available at PATH level and above
				ast_node.file_path = file_path;
				ast_node.language = language;
			} else {
				ast_node.file_path = "";
				ast_node.language = "";
			}

			if (config.source >= SourceLevel::LINES_ONLY) {
				TSPoint start = ts_node_start_point(entry.node);
				TSPoint end = ts_node_end_point(entry.node);
				ast_node.source_start_line = start.row + 1;
				ast_node.source_end_line = end.row + 1;

				// Column and byte-offset information only available at FULL level
				if (config.source >= SourceLevel::FULL) {
					ast_node.source_start_column = start.column + 1;
					ast_node.source_end_column = end.column + 1;
					// Byte offsets stay exactly as tree-sitter reports them:
					// 0-based, half-open. No bounds guard here on purpose —
					// zero-width nodes (MISSING / zero-length ERROR nodes, EOF)
					// have start == end and must report their true position, not
					// be silently zeroed the way the peek extraction below skips
					// them.
					ast_node.source_start_byte = ts_node_start_byte(entry.node);
					ast_node.source_end_byte = ts_node_end_byte(entry.node);
				} else {
					ast_node.source_start_column = 0;
					ast_node.source_end_column = 0;
					ast_node.source_start_byte = 0;
					ast_node.source_end_byte = 0;
				}
			} else {
				// No line/column/byte info
				ast_node.source_start_line = 0;
				ast_node.source_end_line = 0;
				ast_node.source_start_column = 0;
				ast_node.source_end_column = 0;
				ast_node.source_start_byte = 0;
				ast_node.source_end_byte = 0;
			}

			// Tree structure -> FLATTENED FIELDS
			// Only populate structure fields based on config.structure level
			if (config.structure >= StructureLevel::MINIMAL) {
				ast_node.parent_id = entry.parent_id;
				ast_node.depth = entry.depth;
				ast_node.sibling_index = entry.sibling_index;

				// Child/descendant counts only available at FULL level
				if (config.structure >= StructureLevel::FULL) {
					uint32_t child_count = ts_node_child_count(entry.node);
					ast_node.children_count = child_count;
					ast_node.descendant_count = 0; // Will be calculated on second visit
				} else {
					ast_node.children_count = 0;
					ast_node.descendant_count = 0;
				}
			} else {
				// No structure info
				ast_node.parent_id = -1;
				ast_node.depth = 0;
				ast_node.sibling_index = 0;
				ast_node.children_count = 0;
				ast_node.descendant_count = 0;
			}

			// Store child_count for later use regardless of structure level
			uint32_t child_count = ts_node_child_count(entry.node);

			// Context information -> NEW STRUCTURED FIELDS
			// Only populate context fields based on config.context level
			//
			// The root is named by its path, exactly as given (#186): no grammar
			// gives a root a name, and a basename would make two utils.py files
			// indistinguishable. It takes the row's own file_path, so it is
			// '<inline>' for parse_ast and '' below source := 'path', where the
			// caller asked for no path.
			const bool is_root = ts_node_eq(entry.node, root);
			if (config.context >= ContextLevel::NORMALIZED) {
				string raw_name = is_root ? ast_node.file_path : adapter->ExtractNodeName(entry.node, content);
				ast_node.name_raw = SanitizeUTF8(raw_name);
			} else {
				ast_node.name_raw = "";
			}

			// Extract source text (peek) with configurable size and mode
			uint32_t start_byte = ts_node_start_byte(entry.node); // By-value copy
			uint32_t end_byte = ts_node_end_byte(entry.node);     // By-value copy
			// #473: peek 'none' keeps nothing, so it must not copy the slice. The copy
			// grows with nesting depth: every ancestor copies all of its descendants' text.
			const bool peek_none = config.peek == PeekLevel::NONE || config.peek_size == 0;
			if (peek_none) {
				ast_node.peek = ""; // Empty string will become NULL in output
			} else if (start_byte < content.size() && end_byte <= content.size() && end_byte > start_byte) {
				// MEMORY SAFETY: Create owned copy of source text slice
				string source_text = content.substr(start_byte, end_byte - start_byte); // COPY

				// Apply peek configuration and sanitize UTF-8
				if (config.peek == PeekLevel::FULL || config.peek_size == -1) {
					ast_node.peek = SanitizeUTF8(source_text);
				} else if (config.peek == PeekLevel::SMART) {
					// Smart mode: adapt to content size and type
					if (source_text.length() <= 50) {
						// Small nodes: full content
						ast_node.peek = SanitizeUTF8(source_text);
					} else if (source_text.find('\n') == string::npos) {
						// Single-line: truncate at display width
						ast_node.peek =
						    SanitizeUTF8(source_text.length() > 80 ? source_text.substr(0, 77) + "..." : source_text);
					} else {
						// Multi-line: first meaningful line with smart truncation
						size_t newline_pos = source_text.find('\n');
						string first_line = source_text.substr(0, newline_pos);
						ast_node.peek =
						    SanitizeUTF8(first_line.length() > 80 ? first_line.substr(0, 77) + "..." : first_line);
					}
				} else if (config.peek == PeekLevel::CUSTOM) {
					// Custom size mode
					uint32_t effective_size = config.peek_size > 0 ? config.peek_size : 120;
					ast_node.peek = SanitizeUTF8(
					    source_text.length() > effective_size ? source_text.substr(0, effective_size) : source_text);
				} else {
					// Default fallback (shouldn't happen)
					ast_node.peek = SanitizeUTF8(source_text.length() > 120 ? source_text.substr(0, 120) : source_text);
				}
			}

			// Input marker (#448). The comparison is false when sanitising changed a byte
			// or the root stops short of the input (some YAML parses do, without an
			// error). A shortened peek mode never counts, even if it kept every byte.
			// Empty input has a NULL peek, so it does not count either.
			if (is_root) {
				ast_node.input_bytes = static_cast<int64_t>(content.size());
				const bool full_peek = config.peek == PeekLevel::FULL || config.peek_size == -1;
				ast_node.peek_is_input = full_peek && !content.empty() && ast_node.peek == content;
			}

			// Populate semantic type and other fields - pass configs to avoid virtual call
			// Only populate semantic fields based on config.context level
			if (config.context >= ContextLevel::NODE_TYPES_ONLY) {
				PopulateSemanticFieldsTemplated(ast_node, adapter, entry.node, content, node_configs,
				                                anon_node_configs, config);

				// Set IS_EXPORTED on name-binding nodes (declarations AND definitions).
				// NAME_DECLARATION (0x04) bitmask matches both DECLARATION and DEFINITION
				// since DEFINITION (0x06) also has bit 2 set. ast_exports() further
				// narrows to definitions only via is_name_definition().
				//
				// A definition inside a FUNCTION BODY is never visible outside the file,
				// whatever the language's rule says about its name (#148). A method is
				// deliberately NOT excluded: its nearest scope is a class, which is itself
				// reachable from outside.
				//
				// entry.inside_function is carried down the traversal. It replaced a scan
				// of scope_node_stack, which made this answer depend on `structure :=` and
				// on `prune :=` -- see tracker/bugs/056. Dart's function_signature is a
				// SIBLING of function_body, so Dart is covered by OpensFunctionScope (#314).
				//
				// Checked here, before the prune check below, so that prune_internal reads
				// the same answer as :exported, is_exported() and ast_exports().
				if ((ast_node.universal_flags & ASTNodeFlags::NAME_DECLARATION) &&
				    adapter->IsPublicNode(entry.node, content)) {
					if (!entry.inside_function) {
						ast_node.universal_flags |= ASTNodeFlags::IS_EXPORTED;
					}
				}
			} else {
				// No context info - set minimal defaults (use flat fields)
				ast_node.semantic_type = 0;
				ast_node.universal_flags = 0;
				ast_node.arity_bin = 0;
				ast_node.type_normalized = "";
				ast_node.native_extraction_attempted = false;
			}

			// Does THIS node open a function body for its descendants?
			//
			// Carried on the traversal entry rather than pushed on a stack, because a
			// pruned node does `stack.pop_back(); continue;` below and never gets a
			// second visit, so there is no symmetric pop point. Propagating downward
			// needs no pop and is therefore correct under every prune policy.
			//
			// IS_SCOPE is load-bearing. In C++ `function_declarator` is itself a
			// DEFINITION_FUNCTION child of `function_definition`, so without IS_SCOPE
			// every top-level C++ function would look nested inside itself.
			//
			// OpensFunctionScope covers a grammar whose function node does not contain
			// its parameters and body: Dart's are siblings of its name (#314).
			const bool child_inside_function =
			    entry.inside_function ||
			    ((ast_node.universal_flags & ASTNodeFlags::IS_SCOPE) &&
			     (ast_node.semantic_type & 0xFC) == SemanticTypes::DEFINITION_FUNCTION) ||
			    OpensFunctionScope<AdapterType>(ts_node_type(entry.node));

			// === PRUNE CHECK ===
			// Must happen AFTER property extraction (semantic_type, flags, name needed
			// for policy evaluation) and BEFORE emit/scope tracking.
			if (config.has_prune) {
				int prune_action = ShouldPruneNode(ast_node, child_count, config, entry.inside_function);
				if (prune_action == 2) {
					// Subtree prune: drop this node AND all children
					stack.pop_back();
					continue;
				}
				if (prune_action == 1) {
					// Node prune: skip this node but re-parent children
					stack.pop_back();
					if (child_count > 0) {
						for (int32_t i = child_count - 1; i >= 0; i--) {
							TSNode child = ts_node_child(entry.node, i);
							// Re-parent to pruned node's parent, keep same depth
							stack.push_back(
							    {child, entry.parent_id, entry.depth, i, false, 0, child_inside_function});
						}
					}
					continue;
				}
			}

			// === ASSIGN NODE INDEX (deferred until after prune check) ===
			entry.node_index = result.nodes.size();
			stack.back().node_index = entry.node_index;
			ast_node.node_id = entry.node_index;

			// Assign sibling_index: when pruning, use per-parent counters for
			// contiguous sibling indices; otherwise use tree-sitter's index.
			if (config.has_prune) {
				ast_node.sibling_index = sibling_counters[entry.parent_id]++;
			}

			// Track max depth (only for emitted nodes)
			max_depth = std::max(max_depth, entry.depth);

			// Scope tracking: populate the scope struct for every node.
			//   scope.current = nearest enclosing scope (top of stack)
			//   scope.function/class/module_scope = nearest enclosing scope of
			//     that semantic kind (scan stack once per node, cost bounded
			//     by tree depth which is typically 10-20).
			//   scope.stack_data = full chain with kinds (only on IS_SCOPE
			//     nodes; non-scope nodes leave it empty, matching the old
			//     scope_stack sparsity).
			if (config.structure >= StructureLevel::FULL) {
				if (scope_node_stack.empty()) {
					ast_node.scope.current = -1;
				} else {
					ast_node.scope.current = scope_node_stack.back().id;
				}
				// Scan for nearest-of-kind: walk stack from innermost to
				// outermost, taking the first match for each field.
				for (auto it = scope_node_stack.rbegin(); it != scope_node_stack.rend(); ++it) {
					uint8_t base = it->kind & 0xFC; // mask refinement bits
					if (ast_node.scope.function_scope == -1 && base == SemanticTypes::DEFINITION_FUNCTION) {
						ast_node.scope.function_scope = it->id;
					}
					if (ast_node.scope.class_scope == -1 && base == SemanticTypes::DEFINITION_CLASS) {
						ast_node.scope.class_scope = it->id;
					}
					if (ast_node.scope.module_scope == -1 && base == SemanticTypes::DEFINITION_MODULE) {
						ast_node.scope.module_scope = it->id;
					}
					// Short-circuit once all named slots are filled.
					if (ast_node.scope.function_scope != -1 && ast_node.scope.class_scope != -1 &&
					    ast_node.scope.module_scope != -1) {
						break;
					}
				}

				// If this node is a scope boundary, push it (with its kind)
				// and emit the typed stack snapshot for downstream queries.
				if (ast_node.universal_flags & ASTNodeFlags::IS_SCOPE) {
					scope_node_stack.push_back({static_cast<int64_t>(ast_node.node_id), ast_node.semantic_type});
					ast_node.scope.stack_data = scope_node_stack;
					ast_node.scope.has_stack = true;
				}
			}

			// Build qualified_name for named definition nodes.
			// Definition-kind nodes (F/C/V/M) introduce scopes that nested definitions
			// inherit: a variable `self.name` inside __init__ produces the path
			// [{class, User}, {function, __init__}, {variable, name}]. Import/export
			// nodes (I/E) also get a qualified_name path but do NOT push onto
			// scope_stack — they're leaf bindings and shouldn't alter the scope path
			// of subsequent siblings.
			//
			// Collision handling: within a single scope, each (semantic_type, name)
			// pair gets a monotonically increasing occurrence index. The first
			// occurrence of `V[x]` has index=1; the second has index=2; etc. This
			// makes qualified_name unique within a file. Counters are keyed on
			// (semantic_type, name) so V[x] and F[x] in the same scope each track
			// independently — semantic role already disambiguates them.
			//
			// The root is excluded (#186). Most roots are DEFINITION_MODULE, so
			// once named by its path the root would open a segment, and every
			// qualified_name in the file would start M[<path>]. qualified_name
			// is unique within a file; file_path tells files apart.
			if (config.context >= ContextLevel::NORMALIZED && !is_root) {
				char type_code = SemanticTypes::GetQualifiedNamePrefix(ast_node.semantic_type);
				// #360: a constituent function -- the function_declarator of a C++
				// function_definition -- names the function its definition already
				// opened a segment for. A second F[...] segment would give every
				// parameter the path `F[f] F[f] V[a]`. So it takes the definition's
				// path and opens no segment of its own.
				//
				// Only when the top segment IS a function's, which then must be
				// that definition's: a C++ function_definition cannot hold another
				// one directly (a local class's method is under its class segment).
				// When the definition has no name of its own -- `int (*fp(int
				// a))(char) {}` names nothing today -- it opened no segment, and the
				// declarator stays the one that carries the function's name.
				const bool constituent_of_open_function =
				    type_code == 'F' && (ast_node.universal_flags & ASTNodeFlags::IS_CONSTITUENT) &&
				    !scope_stack.empty() &&
				    (scope_stack.back().second.semantic_type & 0xFC) == SemanticTypes::DEFINITION_FUNCTION;
				if (constituent_of_open_function) {
					ast_node.name_qualified_segments.clear();
					ast_node.name_qualified_segments.reserve(scope_stack.size());
					for (auto &scope : scope_stack) {
						ast_node.name_qualified_segments.push_back(scope.second);
					}
				} else if (type_code != '\0' && !ast_node.name_raw.empty()) {
					// Counter key — stable on (semantic_type, name). We mix in the
					// semantic_type byte so V[x] and F[x] don't collide as a single key.
					string counter_key = std::to_string(ast_node.semantic_type) + "\x00" + ast_node.name_raw;
					auto &counts = scope_name_counts.back();
					int &count = counts[counter_key];
					++count;
					QualifiedNameSegment segment {ast_node.semantic_type, ast_node.name_raw, count};
					// Build qualified_name from scope_stack + this new segment.
					ast_node.name_qualified_segments.clear();
					ast_node.name_qualified_segments.reserve(scope_stack.size() + 1);
					for (auto &scope : scope_stack) {
						ast_node.name_qualified_segments.push_back(scope.second);
					}
					ast_node.name_qualified_segments.push_back(segment);
					// Only definition-kind nodes act as scopes for nested definitions.
					// I (import) and E (export) get a qualified_name but don't push.
					const bool is_scope_provider =
					    (type_code == 'F' || type_code == 'C' || type_code == 'V' || type_code == 'M');
					if (is_scope_provider) {
						scope_stack.push_back({entry.node_index, segment});
						// Fresh counter frame for nested definitions inside this scope
						scope_name_counts.push_back({});
					}
				}
			}

			// Update legacy fields for backward compatibility
			ast_node.UpdateComputedLegacyFields();

			// Resource cap: bound the number of nodes materialized from a single
			// input so pathological sources cannot exhaust memory.
			if (config.max_parse_nodes > 0 && result.nodes.size() >= static_cast<size_t>(config.max_parse_nodes)) {
				throw InvalidInputException(
				    "Refusing to extract more than max_parse_nodes (" + std::to_string(config.max_parse_nodes) +
				    ") AST nodes from '" + file_path +
				    "'. Raise the limit with max_parse_nodes := N or disable it with max_parse_nodes := 0");
			}

			result.nodes.push_back(ast_node);

			// Add children to stack in reverse order for correct processing
			// max_depth check: when depth-limited, don't push children
			bool depth_limited = (config.max_depth >= 0 && entry.depth >= static_cast<uint32_t>(config.max_depth));
			if (depth_limited) {
				result.nodes.back().children_count = 0;
			} else {
				int64_t current_id = ast_node.node_id;
				for (int32_t i = child_count - 1; i >= 0; i--) {
					TSNode child = ts_node_child(entry.node, i);
					stack.push_back({child, current_id, entry.depth + 1, i, false, 0, child_inside_function});
				}
			}
		} else {
			// Second visit - get the processed entry for descendant calculation
			auto entry = stack.back();

			// O(1) descendant count calculation!
			// All nodes between entry.node_index+1 and nodes.size() are descendants
			// due to DFS ordering
			// Only update if structure level allows it
			if (config.structure >= StructureLevel::FULL) {
				int32_t descendant_count = result.nodes.size() - entry.node_index - 1;
				result.nodes[entry.node_index].descendant_count = descendant_count;

				// When pruning, children_count must reflect actual emitted children
				// (some may have been pruned, others re-parented from pruned nodes).
				if (config.has_prune) {
					auto it = sibling_counters.find(static_cast<int64_t>(entry.node_index));
					result.nodes[entry.node_index].children_count = (it != sibling_counters.end()) ? it->second : 0;
				}
			}

			// Update legacy fields after descendant count change
			result.nodes[entry.node_index].UpdateComputedLegacyFields();

			// Pop scope node stack if this node is a scope boundary
			if (!scope_node_stack.empty() && scope_node_stack.back().id == static_cast<int64_t>(entry.node_index)) {
				scope_node_stack.pop_back();
			}

			// Pop scope stack if this node pushed a scope.
			// The scope stack should always match: if the top entry's node_index
			// is ahead of the current node, something went wrong with the DFS ordering.
			D_ASSERT(scope_stack.empty() || scope_stack.back().first <= entry.node_index);
			if (!scope_stack.empty() && scope_stack.back().first == entry.node_index) {
				scope_stack.pop_back();
				// scope_name_counts was pushed in lockstep; pop its frame too.
				// Invariant: scope_name_counts.size() == scope_stack.size() + 1
				// (the extra +1 is the always-present root frame, which is never popped).
				D_ASSERT(scope_name_counts.size() > 1);
				scope_name_counts.pop_back();
			}

			stack.pop_back();
		}
	}

	// === TREE-SITTER MEMORY PHASE END ===
	// Smart pointer automatically cleans up tree-sitter memory here.
	// After this point, all TSNode references become INVALID.
	// ASTResult must contain only OWNED, RAII-managed data.

	// Set metadata
	result.parse_time = start_time;
	result.node_count = result.nodes.size();
	result.max_depth = max_depth;

	return result;
}

// Templated version of PopulateSemanticFields - zero virtual calls!
template <typename AdapterType>
void PopulateSemanticFieldsTemplated(ASTNode &node, const AdapterType *adapter, TSNode ts_node, const string &content,
                                     const unordered_map<string, NodeConfig> &node_configs,
                                     const unordered_map<string, NodeConfig> &anon_node_configs,
                                     const ExtractionConfig &config) {
	const bool node_is_named = ts_node_is_named(ts_node);

	// Direct hash lookup - no virtual calls!
	//
	// #215: an UNNAMED node is looked up in the anonymous table first, because
	// a raw_type is not a unique key -- ruby `if` is both the if-statement rule
	// and the bare `if` token, and node-types.json lists it twice. The
	// `.empty()` guard keeps the common case (a grammar with no colliding
	// type) at one extra branch and no second hash of the string.
	const NodeConfig *node_config = nullptr;
	if (!node_is_named && !anon_node_configs.empty()) {
		auto anon_it = anon_node_configs.find(node.type_raw);
		if (anon_it != anon_node_configs.end()) {
			node_config = &anon_it->second;
		}
	}
	if (!node_config) {
		auto config_it = node_configs.find(node.type_raw);
		node_config = (config_it != node_configs.end()) ? &config_it->second : nullptr;
	}

	if (node_config) {
		// STRUCTURED FIELDS: Set semantic info in context
		node.semantic_type = node_config->semantic_type;
		node.universal_flags = node_config->flags;
		// #131 / #250: a declaration keys on the type string; refine by parent/child
		// where the grammar reuses one string for two roles.
		RefineSemanticTypeByContext<AdapterType>(ts_node, node_is_named, node.semantic_type, node.universal_flags);

		// Mask off language-specific refinement bits for semantic type comparison
		uint8_t base_semantic = node.semantic_type & 0xFC;

		// Bug #009: Auto-set IS_SYNTAX_ONLY for delimiter/punctuation nodes
		// These are always pure syntax tokens regardless of what flags say in the .def files.
		// This matches the scope of IsPunctuation() in semantic_types.cpp.
		if (base_semantic == SemanticTypes::PARSER_DELIMITER || base_semantic == SemanticTypes::PARSER_PUNCTUATION) {
			node.universal_flags |= ASTNodeFlags::IS_SYNTAX_ONLY;
		}

		// Issue #208: a raw_type is NOT a unique key across a tree-sitter
		// grammar. The same type STRING names both a rule and the anonymous
		// keyword token that introduces it — ruby `class` is the
		// class-definition rule AND the bare `class` leaf (node-types.json
		// lists it twice, `named: true` and `named: false`). node_configs is
		// keyed by that string alone, so both nodes get the DEFINITION's
		// config, and the keyword leaf was counting as a second class
		// definition in a one-class file.
		//
		// An unnamed node is a grammar token: it has no children and no
		// fields, so it cannot introduce a name and cannot open a scope. Where
		// the config claims it does, the claim belongs to the token's named
		// twin. Clear the role, and mark the token for what it is.
		//
		// Deliberately narrow. "Unnamed implies syntax-only" would also flip
		// operator tokens (python `is`/`not`, declared with no flags), which
		// `prune('syntax')` would then silently delete — a taxonomy-wide change
		// neither #208 nor this fix is about.
		//
		// KEPT after #215 rather than retired. #215 gives the remaining
		// keywords an explicit anonymous declaration, so for those this rule
		// no longer has anything to do -- but it still covers a collision no
		// .def declares, including in the four grammars whose node-types.json
		// this tree cannot read (fsharp, haskell, julia, scala). Removing it in
		// the same change would make any regression unattributable.
		if (!node_is_named &&
		    (node.universal_flags & (ASTNodeFlags::NAME_ROLE_MASK | ASTNodeFlags::IS_SCOPE)) != 0) {
			node.universal_flags &= static_cast<uint8_t>(~(ASTNodeFlags::NAME_ROLE_MASK | ASTNodeFlags::IS_SCOPE));
			node.universal_flags |= ASTNodeFlags::IS_SYNTAX_ONLY;
		}

		// NAME_ROLE (definition vs declaration vs reference) is set
		// explicitly in each language's .def file via the flags column.

		// #64: bare name-binding contexts. A plain identifier is generically a
		// NAME_REFERENCE, but a bare parameter (an identifier directly in a parameter
		// list) introduces a name. Those positions have no distinct wrapper node whose
		// .def flags could carry NAME_DEFINITION, so upgrade the role here from the
		// per-adapter rule. Only touches nodes the .def left as NAME_REFERENCE.
		//
		// A TYPE_* node is never upgraded. The parent-type rules name a parameter
		// wrapper, and in six grammars the parameter's type is a `type_identifier`
		// directly under that wrapper -- `Point` in `f(Point p)` was being flagged as
		// a name the parameter binds, and ast_resolve() then bound uses of `Point` to
		// it. A type names something defined elsewhere; it never introduces a name.
		if ((node.universal_flags & ASTNodeFlags::NAME_ROLE_MASK) == ASTNodeFlags::NAME_REFERENCE &&
		    SemanticTypes::GetKind(node.semantic_type) != SemanticTypes::TYPE) {
			TSNode name_parent = ts_node_parent(ts_node);
			if (!ts_node_is_null(name_parent)) {
				const char *name_parent_type = ts_node_type(name_parent);
				// Parent-type rule (most languages) OR field-precise rule (TS/C#/R, where a
				// defaulted param's value shares the wrapper node with the name).
				if (IsBareNameDefinitionParent<AdapterType>(name_parent_type) ||
				    IsBareNameDefinitionField<AdapterType>(ts_node, name_parent, name_parent_type)) {
					node.universal_flags =
					    (node.universal_flags & ~ASTNodeFlags::NAME_ROLE_MASK) | ASTNodeFlags::NAME_DEFINITION;
				}
			}
		}

		// #360: a C++ function_declarator on a function_definition's declarator
		// path is part of that definition, not a second function. A prototype's
		// declarator is not on such a path and stays a function row of its own.
		// See IsDeclaratorOfEnclosingFunction (native_context_extraction.hpp).
		if (base_semantic == SemanticTypes::DEFINITION_FUNCTION &&
		    IsDeclaratorOfEnclosingFunction<AdapterType>(ts_node)) {
			node.universal_flags |= ASTNodeFlags::IS_CONSTITUENT;
		}

		// NATIVE CONTEXT EXTRACTION: Use template specialization for zero-virtual-call performance
		// Only extract native context if the config level allows it
		if (config.context >= ContextLevel::NATIVE && node_config->native_strategy != NativeExtractionStrategy::NONE) {
			try {
				// Extract native context using compile-time template dispatch with error handling
				node.native =
				    ExtractNativeContextTemplated<AdapterType>(ts_node, content, node_config->native_strategy);

				// Always mark as attempted if we get this far, and set to true if we got any data
				node.native_extraction_attempted = true;
			} catch (const std::exception &e) {
				// Log error but don't fail the entire parsing operation
				node.native_extraction_attempted = false;
			} catch (...) {
				// Catch any other errors
				node.native_extraction_attempted = false;
			}
		} else {
			// Explicitly mark that no extraction was attempted
			node.native_extraction_attempted = false;
		}
	} else {
		// Fallback: use PARSER_CONSTRUCT for unknown types
		node.semantic_type = SemanticTypes::PARSER_CONSTRUCT;
		node.universal_flags = 0;
		node.native_extraction_attempted = false;
	}

	// Set normalized type for display/compatibility
	node.type_normalized = SemanticTypes::GetSemanticTypeName(node.semantic_type);

	// Calculate arity binning
	node.arity_bin = ASTNode::BinArityFibonacci(ts_node_child_count(ts_node));
}

// Legacy template version for backward compatibility
template <typename AdapterType>
ASTResult UnifiedASTBackend::ParseToASTResultTemplated(const AdapterType *adapter, const string &content,
                                                       const string &language, const string &file_path,
                                                       int32_t peek_size, const string &peek_mode) {
	// Convert legacy parameters to ExtractionConfig
	ExtractionConfig config;
	config.peek_size = peek_size;

	// Map legacy peek_mode to PeekLevel
	if (peek_mode == "none") {
		config.peek = PeekLevel::NONE;
	} else if (peek_mode == "smart") {
		config.peek = PeekLevel::SMART;
	} else if (peek_mode == "full") {
		config.peek = PeekLevel::FULL;
	} else if (peek_mode == "compact") {
		config.peek = PeekLevel::SMART; // Map compact to smart
	} else {
		config.peek = PeekLevel::SMART; // Default
	}

	// Call the new version
	return ParseToASTResultTemplated(adapter, content, language, file_path, config);
}

} // namespace duckdb
