#include "unified_ast_backend.hpp"
#include "duckdb_compat.hpp"
#include "unified_ast_backend_impl.hpp"
#include "language_adapter.hpp"
#include "semantic_types.hpp"
#include "semantic_type_logical_type.hpp"
#include "ast_file_utils.hpp"
#include "ast_parsing_task.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"
#include "duckdb/common/file_system.hpp"
#include "duckdb/common/vector_operations/generic_executor.hpp"
#include "duckdb/common/types/vector.hpp"
#include "duckdb/parallel/task_executor.hpp"
#include "duckdb/parallel/task_scheduler.hpp"
#include "utf8proc_wrapper.hpp"
#include <stack>

namespace duckdb {

// SanitizeUTF8 is defined in unified_ast_backend_impl.hpp

// LogicalType for qualified_name column: LIST<STRUCT<semantic_type, name, index>>.
// Each element is one segment of the scope path from outermost to innermost.
LogicalType UnifiedASTBackend::QualifiedNameColumnType() {
	child_list_t<LogicalType> segment_fields;
	segment_fields.push_back({"semantic_type", SemanticTypeLogicalType()});
	segment_fields.push_back({"name", LogicalType::VARCHAR});
	segment_fields.push_back({"index", LogicalType::INTEGER});
	return LogicalType::LIST(LogicalType::STRUCT(std::move(segment_fields)));
}

// Build a single qualified_name LIST<STRUCT> Value from an ASTNode's segments.
// Returns a NULL LIST Value if the node has no qualified_name segments.
Value UnifiedASTBackend::QualifiedNameValue(const vector<QualifiedNameSegment> &segments) {
	auto col_type = QualifiedNameColumnType();
	if (segments.empty()) {
		return Value(col_type);
	}
	auto struct_type = ListType::GetChildType(col_type);
	vector<Value> seg_values;
	seg_values.reserve(segments.size());
	for (const auto &seg : segments) {
		child_list_t<Value> seg_children;
		// semantic_type is stored as UTINYINT but cast to SEMANTIC_TYPE via struct type.
		seg_children.push_back(
		    {"semantic_type", Value::UTINYINT(seg.semantic_type).DefaultCastAs(SemanticTypeLogicalType())});
		seg_children.push_back({"name", Value(seg.name)});
		seg_children.push_back({"index", Value::INTEGER(seg.index)});
		seg_values.push_back(Value::STRUCT(std::move(seg_children)));
	}
	return Value::LIST(struct_type, std::move(seg_values));
}

// LogicalType for the scope column.
//   scope: STRUCT<
//     current BIGINT,
//     function BIGINT,
//     class BIGINT,
//     module BIGINT,
//     stack LIST<STRUCT<id BIGINT, kind SEMANTIC_TYPE>>
//   >
// The named slots (current/function/class/module) are populated on every
// node; stack is sparse (only on IS_SCOPE nodes, matching old scope_stack).
LogicalType UnifiedASTBackend::ScopeColumnType() {
	child_list_t<LogicalType> entry_fields;
	entry_fields.push_back({"id", LogicalType::BIGINT});
	entry_fields.push_back({"kind", SemanticTypeLogicalType()});
	auto entry_type = LogicalType::STRUCT(std::move(entry_fields));

	child_list_t<LogicalType> scope_fields;
	scope_fields.push_back({"current", LogicalType::BIGINT});
	scope_fields.push_back({"function", LogicalType::BIGINT});
	scope_fields.push_back({"class", LogicalType::BIGINT});
	scope_fields.push_back({"module", LogicalType::BIGINT});
	scope_fields.push_back({"stack", LogicalType::LIST(entry_type)});
	return LogicalType::STRUCT(std::move(scope_fields));
}

// Build a single scope STRUCT Value from an ASTNode's ScopeInfo.
// -1 in a slot means "no enclosing scope of that kind" and is surfaced as NULL.
// Stack is NULL (list) when the node isn't itself a scope.
Value UnifiedASTBackend::ScopeValue(const ASTNode::ScopeInfo &scope) {
	auto col_type = ScopeColumnType();
	auto &fields = StructType::GetChildTypes(col_type);
	auto stack_list_type = fields[4].second; // LIST<STRUCT<id, kind>>
	auto entry_type = ListType::GetChildType(stack_list_type);

	auto make_bigint_or_null = [](int64_t v) {
		return v < 0 ? Value(LogicalType::BIGINT) : Value::BIGINT(v);
	};

	child_list_t<Value> children;
	children.push_back({"current", make_bigint_or_null(scope.current)});
	children.push_back({"function", make_bigint_or_null(scope.function_scope)});
	children.push_back({"class", make_bigint_or_null(scope.class_scope)});
	children.push_back({"module", make_bigint_or_null(scope.module_scope)});

	if (scope.has_stack && !scope.stack_data.empty()) {
		vector<Value> stack_values;
		stack_values.reserve(scope.stack_data.size());
		for (const auto &entry : scope.stack_data) {
			child_list_t<Value> entry_children;
			entry_children.push_back({"id", Value::BIGINT(entry.id)});
			entry_children.push_back({"kind", Value::UTINYINT(entry.kind).DefaultCastAs(SemanticTypeLogicalType())});
			stack_values.push_back(Value::STRUCT(std::move(entry_children)));
		}
		children.push_back({"stack", Value::LIST(entry_type, std::move(stack_values))});
	} else {
		children.push_back({"stack", Value(stack_list_type)}); // NULL list
	}
	return Value::STRUCT(std::move(children));
}

// File-local aliases so existing call sites keep their short names.
static LogicalType QualifiedNameColumnType() {
	return UnifiedASTBackend::QualifiedNameColumnType();
}
static Value QualifiedNameValue(const vector<QualifiedNameSegment> &segments) {
	return UnifiedASTBackend::QualifiedNameValue(segments);
}
static LogicalType ScopeColumnType() {
	return UnifiedASTBackend::ScopeColumnType();
}
static Value ScopeValue(const ASTNode::ScopeInfo &scope) {
	return UnifiedASTBackend::ScopeValue(scope);
}

ASTResult UnifiedASTBackend::ParseToASTResult(const string &content, const string &language, const string &file_path,
                                              const ExtractionConfig &config) {
	// Phase 2: Use template-based parsing with ZERO virtual calls!
	auto &registry = LanguageAdapterRegistry::GetInstance();
	return registry.ParseContentTemplated(content, language, file_path, config);
}

// Legacy function for backward compatibility
ASTResult UnifiedASTBackend::ParseToASTResult(const string &content, const string &language, const string &file_path,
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

	return ParseToASTResult(content, language, file_path, config);
}

void UnifiedASTBackend::PopulateSemanticFields(ASTNode &node, const LanguageAdapter *adapter, TSNode ts_node,
                                               const string &content) {
	// Get node configuration (virtual call). Namedness-aware (#215), to stay in
	// step with the templated path below.
	const NodeConfig *config = adapter->GetNodeConfig(node.type_raw, ts_node_is_named(ts_node));

	if (config) {
		// STRUCTURED FIELDS: Set semantic info in context
		node.semantic_type = config->semantic_type;
		node.universal_flags = config->flags;

		// Issue #208: an unnamed tree-sitter node is a grammar token sharing a
		// type string with its named twin (ruby `class`); it can neither bind a
		// name nor open a scope. Kept in step with the live, templated path in
		// PopulateSemanticFieldsTemplated(), which is authoritative — note this
		// legacy entry point has no callers and still lacks that function's
		// punctuation (#009) and bare-parameter (#64) derivations.
		if (!ts_node_is_named(ts_node) &&
		    (node.universal_flags & (ASTNodeFlags::NAME_ROLE_MASK | ASTNodeFlags::IS_SCOPE)) != 0) {
			node.universal_flags &= static_cast<uint8_t>(~(ASTNodeFlags::NAME_ROLE_MASK | ASTNodeFlags::IS_SCOPE));
			node.universal_flags |= ASTNodeFlags::IS_SYNTAX_ONLY;
		}
	} else {
		// Fallback: use PARSER_CONSTRUCT for unknown types
		node.semantic_type = SemanticTypes::PARSER_CONSTRUCT;
		node.universal_flags = 0;
	}

	// Set normalized type for display/compatibility
	node.type_normalized = SemanticTypes::GetSemanticTypeName(node.semantic_type);

	// Calculate arity binning
	node.arity_bin = ASTNode::BinArityFibonacci(ts_node_child_count(ts_node));
}

//==============================================================================
// Extraction Configuration Parsing
//==============================================================================

// Strip the "+schema" suffix from a config parameter string, setting the flag if found.
// Returns the lowercased base value (without the suffix).
static string StripSchemaSuffix(const string &input, bool &has_schema_suffix) {
	string lower = StringUtil::Lower(input);
	if (StringUtil::EndsWith(lower, "+schema")) {
		has_schema_suffix = true;
		return lower.substr(0, lower.size() - 7);
	}
	return lower;
}

ExtractionConfig ParseExtractionConfig(const string &context_str, const string &source_str, const string &structure_str,
                                       const string &peek_str, int32_t peek_size) {
	ExtractionConfig config;
	bool has_schema_suffix = false;

	// Parse context level
	string context_lower = StripSchemaSuffix(context_str, has_schema_suffix);
	if (context_lower == "none") {
		config.context = ContextLevel::NONE;
	} else if (context_lower == "node_types_only") {
		config.context = ContextLevel::NODE_TYPES_ONLY;
	} else if (context_lower == "normalized") {
		config.context = ContextLevel::NORMALIZED;
	} else if (context_lower == "native") {
		config.context = ContextLevel::NATIVE;
	} else {
		throw InvalidInputException(
		    "Invalid context parameter '%s'. Valid values are: 'none', 'node_types_only', 'normalized', 'native' "
		    "(append '+schema' to any value to include full schema columns)",
		    context_str);
	}

	// Parse source level
	string source_lower = StripSchemaSuffix(source_str, has_schema_suffix);
	if (source_lower == "none") {
		config.source = SourceLevel::NONE;
	} else if (source_lower == "path") {
		config.source = SourceLevel::PATH;
	} else if (source_lower == "lines_only") {
		config.source = SourceLevel::LINES_ONLY;
	} else if (source_lower == "lines") {
		config.source = SourceLevel::LINES;
	} else if (source_lower == "full") {
		config.source = SourceLevel::FULL;
	} else {
		throw InvalidInputException(
		    "Invalid source parameter '%s'. Valid values are: 'none', 'path', 'lines_only', 'lines', 'full' "
		    "(append '+schema' to any value to include full schema columns)",
		    source_str);
	}

	// Parse structure level
	string structure_lower = StripSchemaSuffix(structure_str, has_schema_suffix);
	if (structure_lower == "none") {
		config.structure = StructureLevel::NONE;
	} else if (structure_lower == "minimal") {
		config.structure = StructureLevel::MINIMAL;
	} else if (structure_lower == "full") {
		config.structure = StructureLevel::FULL;
	} else {
		throw InvalidInputException("Invalid structure parameter '%s'. Valid values are: 'none', 'minimal', 'full' "
		                            "(append '+schema' to any value to include full schema columns)",
		                            structure_str);
	}

	// Parse peek level
	string peek_lower = StripSchemaSuffix(peek_str, has_schema_suffix);
	if (peek_lower == "none") {
		config.peek = PeekLevel::NONE;
	} else if (peek_lower == "smart") {
		config.peek = PeekLevel::SMART;
	} else if (peek_lower == "full") {
		config.peek = PeekLevel::FULL;
	} else if (peek_lower == "custom") {
		// Custom peek mode (size will be set by peek_size parameter)
		config.peek = PeekLevel::CUSTOM;
	} else {
		// Try to parse as integer for custom size (use peek_lower, which has the +schema suffix stripped)
		try {
			int32_t size = std::stoi(peek_lower);
			if (size >= 0) {
				config.peek = PeekLevel::CUSTOM;
				config.peek_size = size;
			} else {
				throw InvalidInputException("Invalid peek size '%s'. Numeric peek size must be non-negative", peek_str);
			}
		} catch (...) {
			throw InvalidInputException(
			    "Invalid peek parameter '%s'. Valid values are: 'none', 'smart', 'full', a numeric size, "
			    "or any of these with '+schema' appended",
			    peek_str);
		}
	}

	// Override peek_size if provided
	if (peek_size != 120) {
		config.peek_size = peek_size;
	}

	config.include_full_schema = has_schema_suffix;
	return config;
}

void ParseResourceCapParameters(const NamedParamMap &named_parameters, ExtractionConfig &config) {
	for (auto &param : named_parameters) {
		if (param.first == "max_source_bytes") {
			config.max_source_bytes = param.second.GetValue<int64_t>();
		} else if (param.first == "parse_timeout_ms") {
			config.parse_timeout_ms = param.second.GetValue<int64_t>();
		} else if (param.first == "max_parse_nodes") {
			config.max_parse_nodes = param.second.GetValue<int64_t>();
		}
	}
}

string ReadSourceFileWithCap(FileSystem &fs, const string &file_path, int64_t max_source_bytes) {
	auto handle = fs.OpenFile(file_path, FileFlags::FILE_FLAGS_READ);
	auto file_size = fs.GetFileSize(*handle);
	if (file_size < 0) {
		throw IOException("Could not determine size of file: " + file_path);
	}
	// Enforce the cap BEFORE allocating the content buffer so oversized files
	// are rejected cleanly instead of (attempting to) materialize in memory.
	if (max_source_bytes > 0 && file_size > max_source_bytes) {
		throw InvalidInputException(
		    "Refusing to read '" + file_path + "': file is " + to_string(file_size) +
		    " bytes, which exceeds max_source_bytes (" + to_string(max_source_bytes) +
		    "). Raise the limit with max_source_bytes := N or disable it with max_source_bytes := 0");
	}
	string content;
	content.resize(static_cast<size_t>(file_size));
	// FileSystem::Read performs a single read() that may return short (large
	// files, virtual filesystems); loop until every byte is in, and fail loudly
	// instead of returning a NUL-padded tail. Mirrors ASTFileUtils::ReadFileToString.
	idx_t total_read = 0;
	while (total_read < static_cast<idx_t>(file_size)) {
		auto bytes_read = fs.Read(*handle, (void *)(content.data() + total_read), file_size - total_read);
		if (bytes_read <= 0) {
			throw IOException("Unexpected end of file while reading '%s': got %llu of %llu bytes", file_path,
			                  static_cast<uint64_t>(total_read), static_cast<uint64_t>(file_size));
		}
		total_read += static_cast<idx_t>(bytes_read);
	}
	return content;
}

vector<LogicalType> UnifiedASTBackend::GetFlatTableSchema() {
	return {
	    LogicalType::BIGINT,   // node_id
	    LogicalType::VARCHAR,  // type
	    LogicalType::VARCHAR,  // name
	    LogicalType::VARCHAR,  // file_path
	    LogicalType::VARCHAR,  // language
	    LogicalType::UINTEGER, // start_line
	    LogicalType::UINTEGER, // start_column
	    LogicalType::UINTEGER, // end_line
	    LogicalType::UINTEGER, // end_column
	    LogicalType::BIGINT,   // parent_id (stays signed for -1)
	    LogicalType::UINTEGER, // depth
	    LogicalType::INTEGER,  // sibling_index
	    LogicalType::UINTEGER, // children_count
	    LogicalType::UINTEGER, // descendant_count
	    ScopeColumnType(),     // scope STRUCT<current, function, class, module, stack>
	    LogicalType::VARCHAR,  // peek (source_text)
	    // Semantic type fields
	    LogicalType::UTINYINT,    // semantic_type
	    LogicalType::UTINYINT,    // flags (renamed from universal_flags, removed arity_bin)
	    QualifiedNameColumnType() // qualified_name (LIST<STRUCT<semantic_type, name, index>>)
	};
}

vector<string> UnifiedASTBackend::GetFlatTableColumnNames() {
	return {"node_id", "type", "name", "file_path", "language", "start_line", "start_column", "end_line", "end_column",
	        "parent_id", "depth", "sibling_index", "children_count", "descendant_count", "scope", "peek",
	        // Semantic type fields
	        "semantic_type", "flags", "qualified_name"};
}

LogicalType UnifiedASTBackend::GetASTStructSchema() {
	// Create the complete AST struct schema with taxonomy fields
	child_list_t<LogicalType> source_children;
	source_children.push_back(make_pair("file_path", LogicalType::VARCHAR));
	source_children.push_back(make_pair("language", LogicalType::VARCHAR));

	child_list_t<LogicalType> node_children;
	node_children.push_back(make_pair("node_id", LogicalType::BIGINT));
	node_children.push_back(make_pair("type", LogicalType::VARCHAR));
	node_children.push_back(make_pair("name", LogicalType::VARCHAR));
	node_children.push_back(make_pair("qualified_name", QualifiedNameColumnType()));
	node_children.push_back(make_pair("start_line", LogicalType::UINTEGER));
	node_children.push_back(make_pair("end_line", LogicalType::UINTEGER));
	node_children.push_back(make_pair("start_column", LogicalType::UINTEGER));
	node_children.push_back(make_pair("end_column", LogicalType::UINTEGER));
	node_children.push_back(make_pair("parent_id", LogicalType::BIGINT));
	node_children.push_back(make_pair("depth", LogicalType::UINTEGER));
	node_children.push_back(make_pair("sibling_index", LogicalType::INTEGER));
	node_children.push_back(make_pair("children_count", LogicalType::UINTEGER));
	node_children.push_back(make_pair("descendant_count", LogicalType::UINTEGER));
	node_children.push_back(make_pair("scope", ScopeColumnType()));
	node_children.push_back(make_pair("peek", LogicalType::VARCHAR));
	// Semantic type fields
	node_children.push_back(make_pair("semantic_type", LogicalType::UTINYINT));
	node_children.push_back(make_pair("flags", LogicalType::UTINYINT));

	child_list_t<LogicalType> ast_children;
	ast_children.push_back(make_pair("nodes", LogicalType::LIST(LogicalType::STRUCT(node_children))));
	ast_children.push_back(make_pair("source", LogicalType::STRUCT(source_children)));

	return LogicalType::STRUCT(ast_children);
}

//==============================================================================
// NEW: Hierarchical Schema Functions for Structured Field Access
//==============================================================================

vector<LogicalType> UnifiedASTBackend::GetHierarchicalTableSchema() {
	// Source Location STRUCT
	child_list_t<LogicalType> source_children;
	source_children.push_back(make_pair("file_path", LogicalType::VARCHAR));
	source_children.push_back(make_pair("language", LogicalType::VARCHAR));
	source_children.push_back(make_pair("start_line", LogicalType::UINTEGER));
	source_children.push_back(make_pair("start_column", LogicalType::UINTEGER));
	source_children.push_back(make_pair("end_line", LogicalType::UINTEGER));
	source_children.push_back(make_pair("end_column", LogicalType::UINTEGER));

	// Tree Structure STRUCT
	child_list_t<LogicalType> structure_children;
	structure_children.push_back(make_pair("parent_id", LogicalType::BIGINT));
	structure_children.push_back(make_pair("depth", LogicalType::UINTEGER));
	structure_children.push_back(make_pair("sibling_index", LogicalType::INTEGER));
	structure_children.push_back(make_pair("children_count", LogicalType::UINTEGER));
	structure_children.push_back(make_pair("descendant_count", LogicalType::UINTEGER));
	structure_children.push_back(make_pair("scope", ScopeColumnType()));

	// Context Information STRUCT (including native context)
	child_list_t<LogicalType> context_children;
	context_children.push_back(make_pair("name", LogicalType::VARCHAR));
	context_children.push_back(make_pair("qualified_name", QualifiedNameColumnType()));
	context_children.push_back(make_pair("semantic_type", LogicalType::UTINYINT));
	context_children.push_back(make_pair("flags", LogicalType::UTINYINT));

	// Native context STRUCT
	child_list_t<LogicalType> native_children;
	native_children.push_back(make_pair("signature_type", LogicalType::VARCHAR));
	native_children.push_back(
	    make_pair("parameters", LogicalType::LIST(LogicalType::STRUCT({{"name", LogicalType::VARCHAR},
	                                                                   {"type", LogicalType::VARCHAR},
	                                                                   {"default_value", LogicalType::VARCHAR},
	                                                                   {"is_optional", LogicalType::BOOLEAN},
	                                                                   {"is_variadic", LogicalType::BOOLEAN},
	                                                                   {"annotations", LogicalType::VARCHAR}}))));
	native_children.push_back(make_pair("modifiers", LogicalType::LIST(LogicalType::VARCHAR)));
	native_children.push_back(make_pair("annotations", LogicalType::VARCHAR));

	context_children.push_back(make_pair("native", LogicalType::STRUCT(native_children)));

	return {
	    LogicalType::BIGINT,                     // node_id
	    LogicalType::VARCHAR,                    // type (moved to base level)
	    LogicalType::STRUCT(source_children),    // source
	    LogicalType::STRUCT(structure_children), // structure
	    LogicalType::STRUCT(context_children),   // context
	    LogicalType::VARCHAR,                    // peek
	    LogicalType::BIGINT,                     // input_bytes (root only, #448)
	    LogicalType::BOOLEAN                     // peek_is_input (root only, #448)
	};
}

vector<string> UnifiedASTBackend::GetHierarchicalTableColumnNames() {
	return {
	    "node_id",      // BIGINT
	    "type",         // VARCHAR (moved to base level)
	    "source",       // STRUCT(file_path, language, start_line, start_column, end_line, end_column)
	    "structure",    // STRUCT(parent_id, depth, sibling_index, children_count, descendant_count, scope)
	    "context",      // STRUCT(name, qualified_name, semantic_type, flags, native)
	    "peek",         // VARCHAR
	    "input_bytes",  // BIGINT, root only
	    "peek_is_input" // BOOLEAN, root only
	};
}

//==============================================================================
// Dynamic Schema Functions Based on ExtractionConfig
//==============================================================================

vector<LogicalType> UnifiedASTBackend::GetDynamicTableSchema(const ExtractionConfig &config) {
	vector<LogicalType> schema;

	// Always include core columns
	schema.push_back(LogicalType::BIGINT);  // node_id
	schema.push_back(LogicalType::VARCHAR); // type

	// Conditionally include source struct
	if (config.source != SourceLevel::NONE) {
		child_list_t<LogicalType> source_children;
		source_children.push_back(make_pair("file_path", LogicalType::VARCHAR));
		source_children.push_back(make_pair("language", LogicalType::VARCHAR));

		if (config.source >= SourceLevel::LINES_ONLY) {
			source_children.push_back(make_pair("start_line", LogicalType::UINTEGER));
			source_children.push_back(make_pair("end_line", LogicalType::UINTEGER));
		}

		if (config.source >= SourceLevel::FULL) {
			source_children.push_back(make_pair("start_column", LogicalType::UINTEGER));
			source_children.push_back(make_pair("end_column", LogicalType::UINTEGER));
		}

		schema.push_back(LogicalType::STRUCT(source_children));
	}

	// Conditionally include structure struct
	if (config.structure != StructureLevel::NONE) {
		child_list_t<LogicalType> structure_children;

		if (config.structure >= StructureLevel::MINIMAL) {
			structure_children.push_back(make_pair("parent_id", LogicalType::BIGINT));
			structure_children.push_back(make_pair("depth", LogicalType::UINTEGER));
		}

		if (config.structure >= StructureLevel::FULL) {
			structure_children.push_back(make_pair("sibling_index", LogicalType::INTEGER));
			structure_children.push_back(make_pair("children_count", LogicalType::UINTEGER));
			structure_children.push_back(make_pair("descendant_count", LogicalType::UINTEGER));
			structure_children.push_back(make_pair("scope", ScopeColumnType()));
		}

		schema.push_back(LogicalType::STRUCT(structure_children));
	}

	// Conditionally include context struct
	if (config.context != ContextLevel::NONE) {
		child_list_t<LogicalType> context_children;

		if (config.context >= ContextLevel::NODE_TYPES_ONLY) {
			context_children.push_back(make_pair("name", LogicalType::VARCHAR));
		}

		if (config.context >= ContextLevel::NORMALIZED) {
			context_children.push_back(make_pair("qualified_name", QualifiedNameColumnType()));
			context_children.push_back(make_pair("semantic_type", LogicalType::UTINYINT));
			context_children.push_back(make_pair("flags", LogicalType::UTINYINT));
		}

		if (config.context >= ContextLevel::NATIVE) {
			// Native context STRUCT
			child_list_t<LogicalType> native_children;
			native_children.push_back(make_pair("signature_type", LogicalType::VARCHAR));
			native_children.push_back(make_pair(
			    "parameters", LogicalType::LIST(LogicalType::STRUCT({{"name", LogicalType::VARCHAR},
			                                                         {"type", LogicalType::VARCHAR},
			                                                         {"default_value", LogicalType::VARCHAR},
			                                                         {"is_optional", LogicalType::BOOLEAN},
			                                                         {"is_variadic", LogicalType::BOOLEAN},
			                                                         {"annotations", LogicalType::VARCHAR}}))));
			native_children.push_back(make_pair("modifiers", LogicalType::LIST(LogicalType::VARCHAR)));
			native_children.push_back(make_pair("annotations", LogicalType::VARCHAR));

			context_children.push_back(make_pair("native", LogicalType::STRUCT(native_children)));
		}

		schema.push_back(LogicalType::STRUCT(context_children));
	}

	// Conditionally include peek
	if (config.peek != PeekLevel::NONE) {
		schema.push_back(LogicalType::VARCHAR); // peek
	}

	return schema;
}

vector<string> UnifiedASTBackend::GetDynamicTableColumnNames(const ExtractionConfig &config) {
	vector<string> names;

	// Always include core columns
	names.push_back("node_id");
	names.push_back("type");

	// Conditionally include source
	if (config.source != SourceLevel::NONE) {
		names.push_back("source");
	}

	// Conditionally include structure
	if (config.structure != StructureLevel::NONE) {
		names.push_back("structure");
	}

	// Conditionally include context
	if (config.context != ContextLevel::NONE) {
		names.push_back("context");
	}

	// Conditionally include peek
	if (config.peek != PeekLevel::NONE) {
		names.push_back("peek");
	}

	return names;
}

//==============================================================================
// Flat Dynamic Schema Functions Based on ExtractionConfig
//==============================================================================

vector<LogicalType> UnifiedASTBackend::GetFlatDynamicTableSchema(const ExtractionConfig &config) {
	ExtractionConfig schema_config = config.GetSchemaConfig();
	vector<LogicalType> schema;

	// Always include core columns
	schema.push_back(LogicalType::BIGINT);  // node_id
	schema.push_back(LogicalType::VARCHAR); // type

	// Conditionally include context fields
	if (schema_config.context != ContextLevel::NONE) {
		if (schema_config.context >= ContextLevel::NODE_TYPES_ONLY) {
			schema.push_back(SemanticTypeLogicalType()); // semantic_type (custom type with VARCHAR cast)
			schema.push_back(LogicalType::UTINYINT);     // flags
		}
		if (schema_config.context >= ContextLevel::NORMALIZED) {
			schema.push_back(LogicalType::VARCHAR);      // name
			schema.push_back(QualifiedNameColumnType()); // qualified_name
		}
		if (schema_config.context >= ContextLevel::NATIVE) {
			schema.push_back(LogicalType::VARCHAR); // signature_type
			// parameters: LIST of STRUCT with name and type fields
			schema.push_back(LogicalType::LIST(
			    LogicalType::STRUCT({{"name", LogicalType::VARCHAR}, {"type", LogicalType::VARCHAR}})));
			schema.push_back(LogicalType::LIST(LogicalType::VARCHAR)); // modifiers (array of strings)
			schema.push_back(LogicalType::VARCHAR);                    // annotations
			schema.push_back(LogicalType::VARCHAR);                    // receiver (#86)
		}
	}

	// Conditionally include source fields
	if (schema_config.source != SourceLevel::NONE) {
		schema.push_back(LogicalType::VARCHAR); // file_path
		schema.push_back(LogicalType::VARCHAR); // language

		if (schema_config.source >= SourceLevel::LINES_ONLY) {
			schema.push_back(LogicalType::UINTEGER); // start_line
			schema.push_back(LogicalType::UINTEGER); // end_line
		}

		if (schema_config.source >= SourceLevel::FULL) {
			schema.push_back(LogicalType::UINTEGER); // start_column
			schema.push_back(LogicalType::UINTEGER); // end_column
			// Byte offsets: 0-based, half-open. Same FULL gate as the columns.
			schema.push_back(LogicalType::UINTEGER); // start_byte
			schema.push_back(LogicalType::UINTEGER); // end_byte
		}
	}

	// Conditionally include structure fields
	if (schema_config.structure != StructureLevel::NONE) {
		if (schema_config.structure >= StructureLevel::MINIMAL) {
			schema.push_back(LogicalType::BIGINT);   // parent_id
			schema.push_back(LogicalType::UINTEGER); // depth
		}

		if (schema_config.structure >= StructureLevel::FULL) {
			schema.push_back(LogicalType::INTEGER);  // sibling_index
			schema.push_back(LogicalType::UINTEGER); // children_count
			schema.push_back(LogicalType::UINTEGER); // descendant_count
			schema.push_back(ScopeColumnType());     // scope
		}
	}

	// Conditionally include peek
	if (schema_config.peek != PeekLevel::NONE) {
		schema.push_back(LogicalType::VARCHAR); // peek
	}

	// Input marker (#448): always present, always last, NULL off the root.
	schema.push_back(LogicalType::BIGINT);  // input_bytes
	schema.push_back(LogicalType::BOOLEAN); // peek_is_input

	return schema;
}

vector<string> UnifiedASTBackend::GetFlatDynamicTableColumnNames(const ExtractionConfig &config) {
	ExtractionConfig schema_config = config.GetSchemaConfig();
	vector<string> names;

	// Always include core columns
	names.push_back("node_id");
	names.push_back("type");

	// Conditionally include context fields
	if (schema_config.context != ContextLevel::NONE) {
		if (schema_config.context >= ContextLevel::NODE_TYPES_ONLY) {
			names.push_back("semantic_type");
			names.push_back("flags");
		}
		if (schema_config.context >= ContextLevel::NORMALIZED) {
			names.push_back("name");
			names.push_back("qualified_name");
		}
		if (schema_config.context >= ContextLevel::NATIVE) {
			names.push_back("signature_type");
			names.push_back("parameters");
			names.push_back("modifiers");
			names.push_back("annotations");
			names.push_back("receiver"); // #86
		}
	}

	// Conditionally include source fields
	if (schema_config.source != SourceLevel::NONE) {
		names.push_back("file_path");
		names.push_back("language");

		if (schema_config.source >= SourceLevel::LINES_ONLY) {
			names.push_back("start_line");
			names.push_back("end_line");
		}

		if (schema_config.source >= SourceLevel::FULL) {
			names.push_back("start_column");
			names.push_back("end_column");
			// Must stay in lockstep with GetFlatDynamicTableSchema,
			// ProjectToDynamicTable and ConvertASTResultToList in
			// parse_ast_list_function.cpp — see the #86 `receiver` note there
			// for what drift costs.
			names.push_back("start_byte");
			names.push_back("end_byte");
		}
	}

	// Conditionally include structure fields
	if (schema_config.structure != StructureLevel::NONE) {
		if (schema_config.structure >= StructureLevel::MINIMAL) {
			names.push_back("parent_id");
			names.push_back("depth");
		}

		if (schema_config.structure >= StructureLevel::FULL) {
			names.push_back("sibling_index");
			names.push_back("children_count");
			names.push_back("descendant_count");
			names.push_back("scope");
		}
	}

	// Conditionally include peek
	if (schema_config.peek != PeekLevel::NONE) {
		names.push_back("peek");
	}

	// Input marker (#448)
	names.push_back("input_bytes");
	names.push_back("peek_is_input");

	return names;
}

LogicalType UnifiedASTBackend::GetHierarchicalStructSchema() {
	// Create structured schema with organized field groups

	// Source Location group
	child_list_t<LogicalType> source_location_children;
	source_location_children.push_back(make_pair("file_path", LogicalType::VARCHAR));
	source_location_children.push_back(make_pair("language", LogicalType::VARCHAR));
	source_location_children.push_back(make_pair("start_line", LogicalType::UINTEGER));
	source_location_children.push_back(make_pair("start_column", LogicalType::UINTEGER));
	source_location_children.push_back(make_pair("end_line", LogicalType::UINTEGER));
	source_location_children.push_back(make_pair("end_column", LogicalType::UINTEGER));

	// Tree Structure group
	child_list_t<LogicalType> tree_structure_children;
	tree_structure_children.push_back(make_pair("parent_id", LogicalType::BIGINT));
	tree_structure_children.push_back(make_pair("depth", LogicalType::UINTEGER));
	tree_structure_children.push_back(make_pair("sibling_index", LogicalType::INTEGER));
	tree_structure_children.push_back(make_pair("children_count", LogicalType::UINTEGER));
	tree_structure_children.push_back(make_pair("descendant_count", LogicalType::UINTEGER));
	tree_structure_children.push_back(make_pair("scope", ScopeColumnType()));

	// Context Information group (semantic information only)
	child_list_t<LogicalType> context_info_children;
	context_info_children.push_back(make_pair("name", LogicalType::VARCHAR));
	context_info_children.push_back(make_pair("qualified_name", QualifiedNameColumnType()));
	context_info_children.push_back(make_pair("semantic_type", LogicalType::UTINYINT));
	context_info_children.push_back(make_pair("flags", LogicalType::UTINYINT));

	// Node with hierarchical structure
	child_list_t<LogicalType> node_children;
	node_children.push_back(make_pair("node_id", LogicalType::BIGINT));
	node_children.push_back(make_pair("type", LogicalType::VARCHAR));
	node_children.push_back(make_pair("source", LogicalType::STRUCT(source_location_children)));
	node_children.push_back(make_pair("structure", LogicalType::STRUCT(tree_structure_children)));
	node_children.push_back(make_pair("context", LogicalType::STRUCT(context_info_children)));
	node_children.push_back(make_pair("peek", LogicalType::VARCHAR));

	// AST result with metadata
	child_list_t<LogicalType> metadata_children;
	metadata_children.push_back(make_pair("file_path", LogicalType::VARCHAR));
	metadata_children.push_back(make_pair("language", LogicalType::VARCHAR));

	child_list_t<LogicalType> ast_children;
	ast_children.push_back(make_pair("nodes", LogicalType::LIST(LogicalType::STRUCT(node_children))));
	ast_children.push_back(make_pair("metadata", LogicalType::STRUCT(metadata_children)));

	return LogicalType::STRUCT(ast_children);
}

void UnifiedASTBackend::ProjectToTable(const ASTResult &result, DataChunk &output, idx_t &current_row,
                                       idx_t &output_index) {
	// DuckDB automatically handles vector reset via VectorCache system - no manual reset needed

	// Verify output chunk has correct number of columns (19 with combined scope)
	if (output.ColumnCount() != 19) {
		throw InternalException("Output chunk has " + to_string(output.ColumnCount()) + " columns, expected 19");
	}

	// Column index map after consolidating scope_id + scope_stack → scope (col 14):
	//   0:node_id 1:type 2:name 3:file_path 4:language
	//   5:start_line 6:start_column 7:end_line 8:end_column
	//   9:parent_id 10:depth 11:sibling_index 12:children_count 13:descendant_count
	//   14:scope (STRUCT) 15:peek 16:semantic_type 17:flags 18:qualified_name

	// Get output vectors
	auto node_id_vec = CompatFlatDataMutable<int64_t>(output.data[0]);
	auto type_vec = CompatFlatDataMutable<string_t>(output.data[1]);
	auto name_vec = CompatFlatDataMutable<string_t>(output.data[2]);
	auto file_path_vec = CompatFlatDataMutable<string_t>(output.data[3]);
	auto language_vec = CompatFlatDataMutable<string_t>(output.data[4]);
	auto start_line_vec = CompatFlatDataMutable<uint32_t>(output.data[5]);
	auto start_column_vec = CompatFlatDataMutable<uint32_t>(output.data[6]);
	auto end_line_vec = CompatFlatDataMutable<uint32_t>(output.data[7]);
	auto end_column_vec = CompatFlatDataMutable<uint32_t>(output.data[8]);
	auto parent_id_vec = CompatFlatDataMutable<int64_t>(output.data[9]);
	auto depth_vec = CompatFlatDataMutable<uint32_t>(output.data[10]);
	auto sibling_index_vec = CompatFlatDataMutable<int32_t>(output.data[11]);
	auto children_count_vec = CompatFlatDataMutable<uint32_t>(output.data[12]);
	auto descendant_count_vec = CompatFlatDataMutable<uint32_t>(output.data[13]);
	// scope (col 14) is STRUCT<current, function, class, module, stack>; written via SetValue.
	auto peek_vec = CompatFlatDataMutable<string_t>(output.data[15]);
	// Semantic type fields
	auto semantic_type_vec = CompatFlatDataMutable<uint8_t>(output.data[16]);
	auto flags_vec = CompatFlatDataMutable<uint8_t>(output.data[17]);
	// qualified_name is LIST<STRUCT>; written via SetValue, not a direct data pointer.

	// Get validity masks for nullable fields
	auto &name_validity = CompatFlatValidityMutable<>(output.data[2]);
	auto &parent_validity = CompatFlatValidityMutable<>(output.data[9]);
	auto &peek_validity = CompatFlatValidityMutable<>(output.data[15]);

	idx_t count = 0;
	idx_t max_count = STANDARD_VECTOR_SIZE;

	// Start from current_row and process up to STANDARD_VECTOR_SIZE rows
	for (idx_t i = current_row; i < result.nodes.size() && count < max_count; i++) {
		const auto &node = result.nodes[i];

		// Basic fields
		node_id_vec[count] = node.node_id;
		// AGENT J FIX: Ensure string is properly copied to avoid dangling pointers
		string type_copy = string(node.type_raw.c_str());
		type_vec[count] = StringVector::AddString(output.data[1], type_copy);

		if (node.name_raw.empty()) {
			name_validity.SetInvalid(count);
		} else {
			// AGENT J FIX: Ensure string is properly copied to avoid dangling pointers
			string name_copy = string(node.name_raw.c_str());
			name_vec[count] = StringVector::AddString(output.data[2], name_copy);
		}

		// Now that we process each file separately, each result has the correct file_path
		file_path_vec[count] = StringVector::AddString(output.data[3], result.source.file_path);
		language_vec[count] = StringVector::AddString(output.data[4], result.source.language);
		start_line_vec[count] = node.start_line;
		start_column_vec[count] = node.source_start_column;
		end_line_vec[count] = node.end_line;
		end_column_vec[count] = node.source_end_column;

		if (node.parent_index < 0) {
			parent_validity.SetInvalid(count);
		} else {
			parent_id_vec[count] = node.parent_index;
		}

		depth_vec[count] = node.node_depth;
		sibling_index_vec[count] = node.legacy_sibling_index;
		children_count_vec[count] = node.legacy_children_count;
		descendant_count_vec[count] = node.legacy_descendant_count;

		// scope (STRUCT<current, function, class, module, stack>)
		output.SetValue(14, count, ScopeValue(node.scope));

		if (node.peek.empty()) {
			peek_validity.SetInvalid(count);
		} else {
			peek_vec[count] = StringVector::AddString(output.data[15], node.peek);
		}

		// Semantic type fields
		semantic_type_vec[count] = node.semantic_type;
		flags_vec[count] = node.universal_flags;

		// Qualified name (LIST<STRUCT<semantic_type, name, index>>)
		output.SetValue(18, count, QualifiedNameValue(node.name_qualified_segments));

		count++;
		current_row++; // Track which row we're on
	}

	output_index = count;
}

void UnifiedASTBackend::ProjectToDynamicTable(const ASTResult &result, DataChunk &output, idx_t &current_row,
                                              idx_t &output_index, const ExtractionConfig &config) {
	//==============================================================================
	// CRITICAL WARNING TO FUTURE DEVELOPERS: DuckDB Table Function Indexing
	//==============================================================================
	//
	// This function uses a NON-STANDARD pattern that differs from DuckDB conventions:
	//
	// STANDARD DuckDB Pattern:
	//   - Table functions write directly to output[0], output[1], output[2], ...
	//   - Use local count variable: output.data[col].SetValue(count++, value)
	//   - Call output.SetCardinality(count) at end
	//   - No output_index parameter needed
	//
	// OUR Pattern (for streaming/multi-file scenarios):
	//   - output_index is used as a "return value" to indicate rows written
	//   - Always write to indices [0, 1, 2, ...] in current chunk
	//   - Set output_index = count at end to return row count
	//   - Calling function uses output_index for SetCardinality()
	//
	// CRITICAL BUG HISTORY:
	//   - Originally used count for indexing -> BUFFER OVERFLOW
	//   - This caused memory corruption in repeated queries
	//   - Node IDs became NULL, strings became binary garbage
	//   - Root cause: Writing beyond vector boundaries
	//
	// CORRECT INDEXING: Use count directly (start from 0), set output_index = count at end
	//==============================================================================

	// DuckDB automatically handles vector reset via VectorCache system - no manual reset needed

	// Dynamic projection based on ExtractionConfig
	if (output.ColumnCount() == 0) {
		return; // No columns to project
	}

	// schema_config determines which columns exist in the output (for +schema mode).
	// The original config determines whether actual data was computed or NULLs should be written.
	ExtractionConfig schema_config = config.GetSchemaConfig();

	const idx_t chunk_size = STANDARD_VECTOR_SIZE;
	// CRITICAL FIX: Start writing at output_index position, not 0!
	// This prevents multi-file scenarios from overwriting previous files' data.
	// When files A (50 nodes) and B (30 nodes) both fit in one chunk:
	//   - File A writes to positions 0-49
	//   - File B should write to positions 50-79, NOT 0-29
	idx_t count = output_index;
	idx_t col_idx = 0;

	// Track column indices for consistent access (AGENT J FIX)
	idx_t node_id_col = col_idx++;
	idx_t type_col = col_idx++;

	// Get vectors for core columns (always present)
	auto *node_id_vec = CompatFlatDataMutable<int64_t>(output.data[node_id_col]);
	auto *type_vec = CompatFlatDataMutable<string_t>(output.data[type_col]);

	// Context columns based on schema_config.context (AGENT J FIX: Track indices)
	idx_t semantic_type_col = 0, flags_col = 0, name_col = 0;
	uint8_t *semantic_type_vec = nullptr;
	uint8_t *flags_vec = nullptr;
	string_t *name_vec = nullptr;

	// Qualified name column (at NORMALIZED level, not NATIVE).
	// LIST<STRUCT>; written via SetValue so no direct data pointer.
	idx_t qualified_name_col = 0;
	bool have_qualified_name_col = false;

	if (schema_config.context != ContextLevel::NONE) {
		if (schema_config.context >= ContextLevel::NODE_TYPES_ONLY) {
			semantic_type_col = col_idx++;
			flags_col = col_idx++;
			semantic_type_vec = CompatFlatDataMutable<uint8_t>(output.data[semantic_type_col]);
			flags_vec = CompatFlatDataMutable<uint8_t>(output.data[flags_col]);
		}
		if (schema_config.context >= ContextLevel::NORMALIZED) {
			name_col = col_idx++;
			name_vec = CompatFlatDataMutable<string_t>(output.data[name_col]);
			qualified_name_col = col_idx++;
			have_qualified_name_col = true;
		}
	}

	// Native context columns based on schema_config.context
	idx_t signature_type_col = 0, parameters_col = 0, modifiers_col = 0, annotations_col = 0, receiver_col = 0;
	string_t *signature_type_vec = nullptr;
	string_t *annotations_vec = nullptr;
	string_t *receiver_vec = nullptr;
	ValidityMask *signature_type_validity = nullptr;
	ValidityMask *annotations_validity = nullptr;
	ValidityMask *receiver_validity = nullptr;

	if (schema_config.context >= ContextLevel::NATIVE) {
		signature_type_col = col_idx++;
		parameters_col = col_idx++;
		modifiers_col = col_idx++;
		annotations_col = col_idx++;
		receiver_col = col_idx++; // #86 — must match GetFlatDynamicTableSchema/ColumnNames order
		signature_type_vec = CompatFlatDataMutable<string_t>(output.data[signature_type_col]);
		annotations_vec = CompatFlatDataMutable<string_t>(output.data[annotations_col]);
		receiver_vec = CompatFlatDataMutable<string_t>(output.data[receiver_col]);
		signature_type_validity = &CompatFlatValidityMutable<>(output.data[signature_type_col]);
		annotations_validity = &CompatFlatValidityMutable<>(output.data[annotations_col]);
		receiver_validity = &CompatFlatValidityMutable<>(output.data[receiver_col]);
		// Note: parameters and modifiers columns are LIST types, handled separately
	}

	// Source columns based on schema_config.source (AGENT J FIX: Track indices)
	idx_t file_path_col = 0, language_col = 0, start_line_col = 0, end_line_col = 0, start_column_col = 0,
	      end_column_col = 0, start_byte_col = 0, end_byte_col = 0;
	string_t *file_path_vec = nullptr;
	string_t *language_vec = nullptr;
	uint32_t *start_line_vec = nullptr;
	uint32_t *end_line_vec = nullptr;
	uint32_t *start_column_vec = nullptr;
	uint32_t *end_column_vec = nullptr;
	uint32_t *start_byte_vec = nullptr;
	uint32_t *end_byte_vec = nullptr;

	if (schema_config.source != SourceLevel::NONE) {
		file_path_col = col_idx++;
		language_col = col_idx++;
		file_path_vec = CompatFlatDataMutable<string_t>(output.data[file_path_col]);
		language_vec = CompatFlatDataMutable<string_t>(output.data[language_col]);

		if (schema_config.source >= SourceLevel::LINES_ONLY) {
			start_line_col = col_idx++;
			end_line_col = col_idx++;
			start_line_vec = CompatFlatDataMutable<uint32_t>(output.data[start_line_col]);
			end_line_vec = CompatFlatDataMutable<uint32_t>(output.data[end_line_col]);
		}

		if (schema_config.source >= SourceLevel::FULL) {
			start_column_col = col_idx++;
			end_column_col = col_idx++;
			start_byte_col = col_idx++;
			end_byte_col = col_idx++;
			start_column_vec = CompatFlatDataMutable<uint32_t>(output.data[start_column_col]);
			end_column_vec = CompatFlatDataMutable<uint32_t>(output.data[end_column_col]);
			start_byte_vec = CompatFlatDataMutable<uint32_t>(output.data[start_byte_col]);
			end_byte_vec = CompatFlatDataMutable<uint32_t>(output.data[end_byte_col]);
		}
	}

	// Structure columns based on schema_config.structure (AGENT J FIX: Track indices)
	idx_t parent_id_col = 0, depth_col = 0, sibling_index_col = 0, children_count_col = 0, descendant_count_col = 0;
	idx_t scope_col = 0;
	int64_t *parent_id_vec = nullptr;
	uint32_t *depth_vec = nullptr;
	int32_t *sibling_index_vec = nullptr;
	uint32_t *children_count_vec = nullptr;
	uint32_t *descendant_count_vec = nullptr;
	ValidityMask *parent_validity = nullptr;
	bool has_scope_col = false;

	if (schema_config.structure != StructureLevel::NONE) {
		if (schema_config.structure >= StructureLevel::MINIMAL) {
			parent_id_col = col_idx++;
			depth_col = col_idx++;
			parent_id_vec = CompatFlatDataMutable<int64_t>(output.data[parent_id_col]);
			parent_validity = &CompatFlatValidityMutable<>(output.data[parent_id_col]);
			depth_vec = CompatFlatDataMutable<uint32_t>(output.data[depth_col]);
		}

		if (schema_config.structure >= StructureLevel::FULL) {
			sibling_index_col = col_idx++;
			children_count_col = col_idx++;
			descendant_count_col = col_idx++;
			scope_col = col_idx++;
			sibling_index_vec = CompatFlatDataMutable<int32_t>(output.data[sibling_index_col]);
			children_count_vec = CompatFlatDataMutable<uint32_t>(output.data[children_count_col]);
			descendant_count_vec = CompatFlatDataMutable<uint32_t>(output.data[descendant_count_col]);
			has_scope_col = true;
		}
	}

	// Peek column based on schema_config.peek (AGENT J FIX: Track index)
	idx_t peek_col = 0;
	string_t *peek_vec = nullptr;
	ValidityMask *peek_validity = nullptr;

	if (schema_config.peek != PeekLevel::NONE) {
		peek_col = col_idx++;
		peek_vec = CompatFlatDataMutable<string_t>(output.data[peek_col]);
		peek_validity = &CompatFlatValidityMutable<>(output.data[peek_col]);
	}

	// Handle file_path and language per row (not as constant vectors)
	// Constant vectors don't work with multi-file scenarios where different rows have different values

	// Process nodes
	for (idx_t i = current_row; i < result.nodes.size() && count < chunk_size; i++) {
		const auto &node = result.nodes[i];

		// Core columns (always present) - USE TRACKED INDICES (AGENT J FIX)
		node_id_vec[count] = node.node_id;
		type_vec[count] = StringVector::AddString(output.data[type_col], node.type_raw);

		// Context columns — schema_config controls column presence, config controls data
		if (schema_config.context != ContextLevel::NONE) {
			if (schema_config.context >= ContextLevel::NODE_TYPES_ONLY) {
				if (config.context >= ContextLevel::NODE_TYPES_ONLY) {
					semantic_type_vec[count] = node.semantic_type;
					flags_vec[count] = node.universal_flags;
				} else {
					// +schema: column exists but data wasn't computed — NULL
					FlatVector::SetNull(output.data[semantic_type_col], count, true);
					FlatVector::SetNull(output.data[flags_col], count, true);
				}
			}
			if (schema_config.context >= ContextLevel::NORMALIZED) {
				if (config.context >= ContextLevel::NORMALIZED) {
					// AGENT J FIX: Ensure string is properly copied to avoid dangling pointers
					string name_copy = string(node.name_raw.c_str());
					name_vec[count] = StringVector::AddString(output.data[name_col], name_copy);
					// Qualified name (top-level, LIST<STRUCT>)
					output.SetValue(qualified_name_col, count, QualifiedNameValue(node.name_qualified_segments));
				} else {
					// +schema: column exists but data wasn't computed — NULL
					FlatVector::SetNull(output.data[name_col], count, true);
					output.SetValue(qualified_name_col, count, Value(QualifiedNameColumnType()));
				}
			}
			if (schema_config.context >= ContextLevel::NATIVE) {
				if (config.context >= ContextLevel::NATIVE) {
					// Check if native extraction was attempted and has meaningful data
					if (node.native_extraction_attempted) {
						// signature_type: set NULL if empty, otherwise set value
						if (!node.native.signature_type.empty()) {
							signature_type_vec[count] =
							    StringVector::AddString(output.data[signature_type_col], node.native.signature_type);
						} else {
							signature_type_validity->SetInvalid(count);
						}

						// Create LIST of STRUCT for parameters
						// Each parameter is a STRUCT with {name, type} fields
						vector<Value> param_structs;
						for (const auto &param : node.native.parameters) {
							child_list_t<Value> struct_values;
							struct_values.emplace_back("name", Value(param.name));
							struct_values.emplace_back("type", Value(param.type));
							param_structs.push_back(Value::STRUCT(std::move(struct_values)));
						}
						output.SetValue(parameters_col, count,
						                Value::LIST(LogicalType::STRUCT({{"name", LogicalType::VARCHAR},
						                                                 {"type", LogicalType::VARCHAR}}),
						                            std::move(param_structs)));

						// Same for modifiers
						auto modifiers_list_data = CompatFlatDataMutable<list_entry_t>(output.data[modifiers_col]);
						auto &modifiers_child = ListVector::GetEntry(output.data[modifiers_col]);
						auto modifiers_child_data = CompatFlatDataMutable<string_t>(modifiers_child);

						modifiers_list_data[count].offset = ListVector::GetListSize(output.data[modifiers_col]);
						modifiers_list_data[count].length = node.native.modifiers.size();

						for (size_t i = 0; i < node.native.modifiers.size(); i++) {
							idx_t child_idx = modifiers_list_data[count].offset + i;
							if (child_idx >= ListVector::GetListCapacity(output.data[modifiers_col])) {
								ListVector::Reserve(output.data[modifiers_col], (child_idx + 1) * 2);
								modifiers_child_data =
								    CompatFlatDataMutable<string_t>(ListVector::GetEntry(output.data[modifiers_col]));
							}
							modifiers_child_data[child_idx] =
							    StringVector::AddString(modifiers_child, node.native.modifiers[i]);
						}
						ListVector::SetListSize(output.data[modifiers_col],
						                        modifiers_list_data[count].offset + modifiers_list_data[count].length);

						// annotations: set NULL if empty, otherwise set value
						if (!node.native.annotations.empty()) {
							annotations_vec[count] =
							    StringVector::AddString(output.data[annotations_col], node.native.annotations);
						} else {
							annotations_validity->SetInvalid(count);
						}

						// receiver (#86): set NULL if empty, otherwise set value
						if (!node.native.receiver.empty()) {
							receiver_vec[count] =
							    StringVector::AddString(output.data[receiver_col], node.native.receiver);
						} else {
							receiver_validity->SetInvalid(count);
						}
					} else {
						// No native extraction attempted - set all native fields to NULL
						signature_type_validity->SetInvalid(count);
						annotations_validity->SetInvalid(count);
						receiver_validity->SetInvalid(count); // #86

						// For LIST types, create empty lists with proper indexing
						auto list_data = CompatFlatDataMutable<list_entry_t>(output.data[parameters_col]);
						auto modifiers_list_data = CompatFlatDataMutable<list_entry_t>(output.data[modifiers_col]);

						// Set empty list entries for both parameters and modifiers
						list_data[count].offset = ListVector::GetListSize(output.data[parameters_col]);
						list_data[count].length = 0; // Empty list

						modifiers_list_data[count].offset = ListVector::GetListSize(output.data[modifiers_col]);
						modifiers_list_data[count].length = 0; // Empty list
					}
				} else {
					// +schema: native columns exist but data wasn't computed — NULL
					signature_type_validity->SetInvalid(count);
					annotations_validity->SetInvalid(count);
					receiver_validity->SetInvalid(count); // #86

					// For LIST types, create empty lists with proper indexing
					auto list_data = CompatFlatDataMutable<list_entry_t>(output.data[parameters_col]);
					auto modifiers_list_data = CompatFlatDataMutable<list_entry_t>(output.data[modifiers_col]);

					list_data[count].offset = ListVector::GetListSize(output.data[parameters_col]);
					list_data[count].length = 0;

					modifiers_list_data[count].offset = ListVector::GetListSize(output.data[modifiers_col]);
					modifiers_list_data[count].length = 0;
				}
			}
		}

		// Source columns — schema_config controls column presence, config controls data
		if (schema_config.source != SourceLevel::NONE) {
			if (config.source != SourceLevel::NONE) {
				// Set file_path and language per row (multi-file scenarios need different values per row)
				file_path_vec[count] = StringVector::AddString(output.data[file_path_col], result.source.file_path);
				language_vec[count] = StringVector::AddString(output.data[language_col], result.source.language);
			} else {
				// +schema: column exists but data wasn't computed — NULL
				FlatVector::SetNull(output.data[file_path_col], count, true);
				FlatVector::SetNull(output.data[language_col], count, true);
			}

			if (schema_config.source >= SourceLevel::LINES_ONLY) {
				if (config.source >= SourceLevel::LINES_ONLY) {
					start_line_vec[count] = node.start_line;
					end_line_vec[count] = node.end_line;
				} else {
					// +schema: column exists but data wasn't computed — NULL
					FlatVector::SetNull(output.data[start_line_col], count, true);
					FlatVector::SetNull(output.data[end_line_col], count, true);
				}
			}

			if (schema_config.source >= SourceLevel::FULL) {
				if (config.source >= SourceLevel::FULL) {
					start_column_vec[count] = node.source_start_column;
					end_column_vec[count] = node.source_end_column;
					start_byte_vec[count] = node.source_start_byte;
					end_byte_vec[count] = node.source_end_byte;
				} else {
					// +schema: column exists but data wasn't computed — NULL
					FlatVector::SetNull(output.data[start_column_col], count, true);
					FlatVector::SetNull(output.data[end_column_col], count, true);
					FlatVector::SetNull(output.data[start_byte_col], count, true);
					FlatVector::SetNull(output.data[end_byte_col], count, true);
				}
			}
		}

		// Structure columns — schema_config controls column presence, config controls data
		if (schema_config.structure != StructureLevel::NONE) {
			if (schema_config.structure >= StructureLevel::MINIMAL) {
				if (config.structure >= StructureLevel::MINIMAL) {
					if (node.parent_index < 0) {
						parent_validity->SetInvalid(count);
					} else {
						parent_id_vec[count] = node.parent_index;
					}
					depth_vec[count] = node.node_depth;
				} else {
					// +schema: column exists but data wasn't computed — NULL
					FlatVector::SetNull(output.data[parent_id_col], count, true);
					FlatVector::SetNull(output.data[depth_col], count, true);
				}
			}

			if (schema_config.structure >= StructureLevel::FULL) {
				if (config.structure >= StructureLevel::FULL) {
					sibling_index_vec[count] = node.legacy_sibling_index;
					children_count_vec[count] = node.legacy_children_count;
					descendant_count_vec[count] = node.legacy_descendant_count;

					// scope STRUCT<current, function, class, module, stack>
					output.SetValue(scope_col, count, ScopeValue(node.scope));
				} else {
					// +schema: column exists but data wasn't computed — NULL
					FlatVector::SetNull(output.data[sibling_index_col], count, true);
					FlatVector::SetNull(output.data[children_count_col], count, true);
					FlatVector::SetNull(output.data[descendant_count_col], count, true);
					FlatVector::SetNull(output.data[scope_col], count, true);
				}
			}
		}

		// Peek column — schema_config controls column presence, config controls data
		if (schema_config.peek != PeekLevel::NONE) {
			if (config.peek != PeekLevel::NONE) {
				if (node.peek.empty()) {
					peek_validity->SetInvalid(count);
				} else {
					peek_vec[count] = StringVector::AddString(output.data[peek_col], node.peek);
				}
			} else {
				// +schema: column exists but data wasn't computed — NULL
				peek_validity->SetInvalid(count);
			}
		}

		// Input marker (#448): the next two columns, after whatever came before.
		if (node.input_bytes >= 0) {
			CompatFlatDataMutable<int64_t>(output.data[col_idx])[count] = node.input_bytes;
			CompatFlatDataMutable<bool>(output.data[col_idx + 1])[count] = node.peek_is_input;
		} else {
			FlatVector::SetNull(output.data[col_idx], count, true);
			FlatVector::SetNull(output.data[col_idx + 1], count, true);
		}

		count++;
		current_row++;
	}

	output_index = count;
}

Value UnifiedASTBackend::CreateASTStruct(const ASTResult &result) {
	// Create source struct
	child_list_t<Value> source_children;
	source_children.push_back(make_pair("file_path", Value(result.source.file_path)));
	source_children.push_back(make_pair("language", Value(result.source.language)));
	Value source_value = Value::STRUCT(source_children);

	// Create nodes array
	vector<Value> node_values;
	node_values.reserve(result.nodes.size());

	for (const auto &node : result.nodes) {
		child_list_t<Value> node_children;
		node_children.push_back(make_pair("node_id", Value::BIGINT(node.node_id)));
		node_children.push_back(make_pair("type", Value(node.type_raw)));
		node_children.push_back(make_pair("name", Value(node.name_raw)));
		node_children.push_back(make_pair("qualified_name", QualifiedNameValue(node.name_qualified_segments)));
		node_children.push_back(make_pair("start_line", Value::UINTEGER(node.start_line)));
		node_children.push_back(make_pair("end_line", Value::UINTEGER(node.end_line)));
		node_children.push_back(make_pair("start_column", Value::UINTEGER(node.start_column)));
		node_children.push_back(make_pair("end_column", Value::UINTEGER(node.end_column)));
		node_children.push_back(
		    make_pair("parent_id", node.parent_index >= 0 ? Value::BIGINT(node.parent_index) : Value()));
		node_children.push_back(make_pair("depth", Value::UINTEGER(node.node_depth)));
		node_children.push_back(make_pair("sibling_index", Value::INTEGER(node.legacy_sibling_index)));
		node_children.push_back(make_pair("children_count", Value::UINTEGER(node.legacy_children_count)));
		node_children.push_back(make_pair("descendant_count", Value::UINTEGER(node.legacy_descendant_count)));
		// scope STRUCT<current, function, class, module, stack>
		node_children.push_back(make_pair("scope", ScopeValue(node.scope)));
		node_children.push_back(make_pair("peek", Value(node.peek)));
		// Semantic type fields
		node_children.push_back(make_pair("semantic_type", Value::UTINYINT(node.semantic_type)));
		node_children.push_back(make_pair("flags", Value::UTINYINT(node.universal_flags)));

		node_values.push_back(Value::STRUCT(node_children));
	}

	// Create AST struct with proper node schema
	child_list_t<LogicalType> node_schema;
	node_schema.push_back(make_pair("node_id", LogicalType::BIGINT));
	node_schema.push_back(make_pair("type", LogicalType::VARCHAR));
	node_schema.push_back(make_pair("name", LogicalType::VARCHAR));
	node_schema.push_back(make_pair("qualified_name", QualifiedNameColumnType()));
	node_schema.push_back(make_pair("start_line", LogicalType::UINTEGER));
	node_schema.push_back(make_pair("end_line", LogicalType::UINTEGER));
	node_schema.push_back(make_pair("start_column", LogicalType::UINTEGER));
	node_schema.push_back(make_pair("end_column", LogicalType::UINTEGER));
	node_schema.push_back(make_pair("parent_id", LogicalType::BIGINT));
	node_schema.push_back(make_pair("depth", LogicalType::UINTEGER));
	node_schema.push_back(make_pair("sibling_index", LogicalType::INTEGER));
	node_schema.push_back(make_pair("children_count", LogicalType::UINTEGER));
	node_schema.push_back(make_pair("descendant_count", LogicalType::UINTEGER));
	node_schema.push_back(make_pair("scope", ScopeColumnType()));
	node_schema.push_back(make_pair("peek", LogicalType::VARCHAR));
	node_schema.push_back(make_pair("semantic_type", LogicalType::UTINYINT));
	node_schema.push_back(make_pair("flags", LogicalType::UTINYINT));

	child_list_t<Value> ast_children;
	ast_children.push_back(make_pair("nodes", Value::LIST(LogicalType::STRUCT(node_schema), node_values)));
	ast_children.push_back(make_pair("source", source_value));

	return Value::STRUCT(ast_children);
}

Value UnifiedASTBackend::CreateASTStructValue(const ASTResult &result) {
	// Same as CreateASTStruct for now - both return a single struct value
	return CreateASTStruct(result);
}

//==============================================================================
// NEW: Hierarchical Table and Struct Functions
//==============================================================================

void UnifiedASTBackend::ProjectToHierarchicalTable(const ASTResult &result, DataChunk &output, idx_t &current_row,
                                                   idx_t &output_index) {
	// Verify output chunk has correct number of columns (6 for hierarchical STRUCT schema)
	if (output.ColumnCount() != 6) {
		throw InternalException("Output chunk has " + to_string(output.ColumnCount()) +
		                        " columns, expected 6 for hierarchical STRUCT schema");
	}

	// Get output vectors for hierarchical schema: node_id, type, source, structure, context, peek
	auto node_id_vec = CompatFlatDataMutable<int64_t>(output.data[0]);
	auto type_vec = CompatFlatDataMutable<string_t>(output.data[1]);
	auto &source_vector = output.data[2];    // STRUCT column
	auto &structure_vector = output.data[3]; // STRUCT column
	auto &context_vector = output.data[4];   // STRUCT column
	auto peek_vec = CompatFlatDataMutable<string_t>(output.data[5]);

	// Get validity masks
	auto &peek_validity = CompatFlatValidityMutable<>(output.data[5]);

	idx_t count = 0;
	idx_t max_count = STANDARD_VECTOR_SIZE;

	// Process rows using NEW STRUCTURED FIELDS and create STRUCT values
	for (idx_t i = current_row; i < result.nodes.size() && count < max_count; i++) {
		const auto &node = result.nodes[i];
		idx_t row_idx = count;

		// Core identity
		node_id_vec[row_idx] = node.node_id;
		// AGENT J FIX: Ensure string is properly copied to avoid dangling pointers
		string type_copy = string(node.type_raw.c_str());
		type_vec[row_idx] = StringVector::AddString(output.data[1], type_copy);

		// Create source STRUCT (use legacy fields for now)
		child_list_t<Value> source_values;
		source_values.push_back(make_pair("file_path", Value(result.source.file_path)));
		source_values.push_back(make_pair("language", Value(result.source.language)));
		source_values.push_back(make_pair("start_line", Value::UINTEGER(node.start_line)));
		source_values.push_back(make_pair("start_column", Value::UINTEGER(node.start_column)));
		source_values.push_back(make_pair("end_line", Value::UINTEGER(node.end_line)));
		source_values.push_back(make_pair("end_column", Value::UINTEGER(node.end_column)));
		Value source_struct = Value::STRUCT(source_values);
		CompatFlatDataMutable<Value>(source_vector)[row_idx] = source_struct;

		// Create structure STRUCT (use legacy fields for now)
		child_list_t<Value> structure_values;
		if (node.parent_index < 0) {
			structure_values.push_back(make_pair("parent_id", Value())); // NULL
		} else {
			structure_values.push_back(make_pair("parent_id", Value::BIGINT(node.parent_index)));
		}
		structure_values.push_back(make_pair("depth", Value::UINTEGER(node.node_depth)));
		structure_values.push_back(make_pair("sibling_index", Value::INTEGER(node.legacy_sibling_index)));
		structure_values.push_back(make_pair("children_count", Value::UINTEGER(node.legacy_children_count)));
		structure_values.push_back(make_pair("descendant_count", Value::UINTEGER(node.legacy_descendant_count)));
		structure_values.push_back(make_pair("scope", ScopeValue(node.scope)));
		Value structure_struct = Value::STRUCT(structure_values);
		CompatFlatDataMutable<Value>(structure_vector)[row_idx] = structure_struct;

		// Create context STRUCT (use legacy fields for now)
		child_list_t<Value> context_values;
		context_values.push_back(make_pair("type", Value(node.type_raw)));
		if (!node.name_raw.empty()) {
			context_values.push_back(make_pair("name", Value(node.name_raw)));
		} else {
			context_values.push_back(make_pair("name", Value())); // NULL
		}
		context_values.push_back(make_pair("qualified_name", QualifiedNameValue(node.name_qualified_segments)));
		context_values.push_back(make_pair("semantic_type", Value::UTINYINT(node.semantic_type)));
		context_values.push_back(make_pair("flags", Value::UTINYINT(node.universal_flags)));
		Value context_struct = Value::STRUCT(context_values);
		CompatFlatDataMutable<Value>(context_vector)[row_idx] = context_struct;

		// Content Preview
		if (!node.peek.empty()) {
			peek_vec[row_idx] = StringVector::AddString(output.data[4], node.peek);
		} else {
			peek_validity.SetInvalid(row_idx);
		}

		count++;
		current_row++;
	}

	output_index = count;
}

void UnifiedASTBackend::ProjectToHierarchicalTableStreaming(const vector<ASTNode> &nodes, DataChunk &output,
                                                            idx_t start_row, idx_t &output_index,
                                                            const ASTSource &source_info) {
	// EXPERIMENTAL: Remove ListVector reset to test if DuckDB handles this automatically
	// The issue might be that we're interfering with DuckDB's natural DataChunk lifecycle

	// COMPREHENSIVE FIX: Two-pass approach to avoid ALL vector buffer interference
	// Pass 1: Collect all data in local C++ structures
	// Pass 2: Build all vectors separately using collected data

	// Local data structures for collection
	struct RowData {
		// Core fields
		int64_t node_id;
		string type;

		// Source fields
		string file_path;
		string language;
		uint32_t start_line, start_column, end_line, end_column;

		// Structure fields
		int64_t parent_id;
		bool has_parent;
		uint32_t depth, children_count, descendant_count;
		int32_t sibling_index;
		ASTNode::ScopeInfo scope;

		// Context fields
		string name;
		bool has_name;
		uint8_t semantic_type;
		uint8_t flags;

		// Native context fields
		bool has_native_context;
		string signature_type;
		bool has_signature_type;
		vector<ParameterInfo> parameters;
		vector<string> modifiers;
		vector<QualifiedNameSegment> qualified_name_segments;
		string annotations;
		bool has_annotations;

		// Peek field
		string peek;
		bool has_peek;
	};

	vector<RowData> collected_rows;

	// Verify output chunk has correct number of columns (8 for hierarchical STRUCT schema)
	if (output.ColumnCount() != 8) {
		throw InternalException("Output chunk has " + to_string(output.ColumnCount()) +
		                        " columns, expected 8 for hierarchical STRUCT schema");
	}

	// PASS 1: Collect all data in local C++ structures (NO vector operations)
	idx_t max_rows = STANDARD_VECTOR_SIZE - output_index; // Available space in output chunk
	idx_t rows_to_process = MinValue<idx_t>(nodes.size() - start_row, max_rows);

	collected_rows.reserve(rows_to_process);

	for (idx_t i = 0; i < rows_to_process; i++) {
		const auto &node = nodes[start_row + i];
		RowData row_data;

		// Core fields
		row_data.node_id = node.node_id;
		// SAFETY: Ensure we create a proper copy of the tree-sitter string
		// rather than potentially holding a dangling pointer
		row_data.type = std::string(node.type_raw);

		// Source fields - ensure proper string copies
		row_data.file_path = std::string(source_info.file_path);
		row_data.language = std::string(source_info.language);
		row_data.start_line = node.start_line;
		row_data.start_column = node.start_column;
		row_data.end_line = node.end_line;
		row_data.end_column = node.end_column;

		// Structure fields
		row_data.has_parent = (node.parent_index >= 0);
		row_data.parent_id = node.parent_index;
		row_data.depth = node.node_depth;
		row_data.sibling_index = node.legacy_sibling_index;
		row_data.children_count = node.legacy_children_count;
		row_data.descendant_count = node.legacy_descendant_count;
		row_data.scope = node.scope;

		// Context fields - ensure proper string copies
		row_data.has_name = !node.name_raw.empty();
		row_data.name = std::string(node.name_raw);
		row_data.semantic_type = node.semantic_type;
		row_data.flags = node.universal_flags;

		// Qualified name (top-level, from name_qualified_segments)
		row_data.qualified_name_segments = node.name_qualified_segments;

		// Native context fields
		row_data.has_native_context = node.native_extraction_attempted;
		if (row_data.has_native_context) {
			row_data.has_signature_type = !node.native.signature_type.empty();
			row_data.signature_type = node.native.signature_type;

			// Copy parameters and modifiers to local vectors (NO DuckDB vector operations)
			row_data.parameters = node.native.parameters;
			row_data.modifiers = node.native.modifiers;

			row_data.has_annotations = !node.native.annotations.empty();
			row_data.annotations = node.native.annotations;
		}

		// Peek field
		row_data.has_peek = !node.peek.empty();
		row_data.peek = node.peek;

		collected_rows.push_back(std::move(row_data));
	}

	// PASS 2: Build all DuckDB vectors using collected data (SAFE - no interference)

	// Get output vectors for new 6-column schema: node_id, type, source, structure, context, peek
	auto node_id_vec = CompatFlatDataMutable<int64_t>(output.data[0]);
	auto type_vec = CompatFlatDataMutable<string_t>(output.data[1]);
	auto peek_vec = CompatFlatDataMutable<string_t>(output.data[5]);
	auto &peek_validity = CompatFlatValidityMutable<>(output.data[5]);

	// Get STRUCT child vectors using StructVector::GetEntries()
	auto &source_entries = StructVector::GetEntries(output.data[2]);
	auto &structure_entries = StructVector::GetEntries(output.data[3]);
	auto &context_entries = StructVector::GetEntries(output.data[4]);

	// Source STRUCT child vectors
	auto source_file_path_vec = CompatFlatDataMutable<string_t>(CompatStructEntry(source_entries[0]));
	auto source_language_vec = CompatFlatDataMutable<string_t>(CompatStructEntry(source_entries[1]));
	auto source_start_line_vec = CompatFlatDataMutable<uint32_t>(CompatStructEntry(source_entries[2]));
	auto source_start_column_vec = CompatFlatDataMutable<uint32_t>(CompatStructEntry(source_entries[3]));
	auto source_end_line_vec = CompatFlatDataMutable<uint32_t>(CompatStructEntry(source_entries[4]));
	auto source_end_column_vec = CompatFlatDataMutable<uint32_t>(CompatStructEntry(source_entries[5]));

	// Structure STRUCT child vectors
	auto structure_parent_id_vec = CompatFlatDataMutable<int64_t>(CompatStructEntry(structure_entries[0]));
	auto &structure_parent_validity = CompatFlatValidityMutable<>(CompatStructEntry(structure_entries[0]));
	auto structure_depth_vec = CompatFlatDataMutable<uint32_t>(CompatStructEntry(structure_entries[1]));
	auto structure_sibling_index_vec = CompatFlatDataMutable<int32_t>(CompatStructEntry(structure_entries[2]));
	auto structure_children_count_vec = CompatFlatDataMutable<uint32_t>(CompatStructEntry(structure_entries[3]));
	auto structure_descendant_count_vec = CompatFlatDataMutable<uint32_t>(CompatStructEntry(structure_entries[4]));
	// structure_entries[5] is scope STRUCT<current, function, class, module, stack>;
	// written via SetValue on the containing struct.
	auto &structure_scope_vec = CompatStructEntry(structure_entries[5]);

	// Context STRUCT child vectors
	auto context_name_vec = CompatFlatDataMutable<string_t>(CompatStructEntry(context_entries[0]));
	auto &context_name_validity = CompatFlatValidityMutable<>(CompatStructEntry(context_entries[0]));
	// qualified_name (context_entries[1]) is LIST<STRUCT>; written via SetValue.
	auto context_semantic_type_vec = CompatFlatDataMutable<uint8_t>(CompatStructEntry(context_entries[2]));
	auto context_flags_vec = CompatFlatDataMutable<uint8_t>(CompatStructEntry(context_entries[3]));

	// Native context STRUCT child vectors
	auto &native_entries = StructVector::GetEntries(CompatStructEntry(context_entries[4]));
	auto &native_validity = CompatFlatValidityMutable<>(CompatStructEntry(context_entries[4]));

	// Get native field vectors
	auto native_signature_type_vec = CompatFlatDataMutable<string_t>(CompatStructEntry(native_entries[0]));
	auto &native_signature_type_validity = CompatFlatValidityMutable<>(CompatStructEntry(native_entries[0]));
	auto native_annotations_vec = CompatFlatDataMutable<string_t>(CompatStructEntry(native_entries[3]));
	auto &native_annotations_validity = CompatFlatValidityMutable<>(CompatStructEntry(native_entries[3]));
	// parameters and modifiers are LISTs; written via SetValue, like qualified_name.
	auto &native_parameters_vec = CompatStructEntry(native_entries[1]);
	auto &native_modifiers_vec = CompatStructEntry(native_entries[2]);
	auto parameter_type = ListType::GetChildType(native_parameters_vec.GetType());

	// Process all collected rows - populate basic fields first
	for (idx_t i = 0; i < collected_rows.size(); i++) {
		const auto &row_data = collected_rows[i];
		idx_t row_idx = output_index + i;

		// Core fields
		node_id_vec[row_idx] = row_data.node_id;
		auto type_string = StringVector::AddString(output.data[1], row_data.type);
		type_vec[row_idx] = type_string;

		// Source fields. Strings go through StringVector::AddString on the STRUCT child
		// vector: collected_rows is freed when this function returns, and a string_t over
		// 12 bytes only points at its text (#416).
		source_file_path_vec[row_idx] =
		    StringVector::AddString(CompatStructEntry(source_entries[0]), row_data.file_path);
		source_language_vec[row_idx] = StringVector::AddString(CompatStructEntry(source_entries[1]), row_data.language);
		source_start_line_vec[row_idx] = row_data.start_line;
		source_start_column_vec[row_idx] = row_data.start_column;
		source_end_line_vec[row_idx] = row_data.end_line;
		source_end_column_vec[row_idx] = row_data.end_column;

		// Structure fields - populate child vectors directly (safe approach)
		if (row_data.has_parent) {
			structure_parent_id_vec[row_idx] = row_data.parent_id;
		} else {
			structure_parent_validity.SetInvalid(row_idx);
		}
		structure_depth_vec[row_idx] = row_data.depth;
		structure_sibling_index_vec[row_idx] = row_data.sibling_index;
		structure_children_count_vec[row_idx] = row_data.children_count;
		structure_descendant_count_vec[row_idx] = row_data.descendant_count;

		// scope STRUCT<current, function, class, module, stack>
		structure_scope_vec.SetValue(row_idx, ScopeValue(row_data.scope));

		// Context fields - populate child vectors directly (safe approach)
		if (row_data.has_name) {
			context_name_vec[row_idx] = StringVector::AddString(CompatStructEntry(context_entries[0]), row_data.name);
		} else {
			context_name_validity.SetInvalid(row_idx);
		}
		// Qualified name (top-level context field, LIST<STRUCT<semantic_type, name, index>>)
		CompatStructEntry(context_entries[1]).SetValue(row_idx, QualifiedNameValue(row_data.qualified_name_segments));
		context_semantic_type_vec[row_idx] = row_data.semantic_type;
		context_flags_vec[row_idx] = row_data.flags;

		// Native context fields - populate with extracted data
		if (row_data.has_native_context || !row_data.signature_type.empty()) {
			// Populate native context struct fields
			if (row_data.has_signature_type) {
				native_signature_type_vec[row_idx] =
				    StringVector::AddString(CompatStructEntry(native_entries[0]), row_data.signature_type);
			} else {
				native_signature_type_validity.SetInvalid(row_idx);
			}

			if (row_data.has_annotations) {
				native_annotations_vec[row_idx] =
				    StringVector::AddString(CompatStructEntry(native_entries[3]), row_data.annotations);
			} else {
				native_annotations_validity.SetInvalid(row_idx);
			}

			// Every LIST row must be written: an unwritten list_entry_t holds garbage offset
			// and length, and hashing it crashed EXCEPT ALL (#416).
			vector<Value> parameter_values;
			for (const auto &param : row_data.parameters) {
				parameter_values.push_back(Value::STRUCT({{"name", Value(param.name)},
				                                          {"type", Value(param.type)},
				                                          {"default_value", Value(param.default_value)},
				                                          {"is_optional", Value::BOOLEAN(param.is_optional)},
				                                          {"is_variadic", Value::BOOLEAN(param.is_variadic)},
				                                          {"annotations", Value(param.annotations)}}));
			}
			native_parameters_vec.SetValue(row_idx, Value::LIST(parameter_type, std::move(parameter_values)));

			vector<Value> modifier_values;
			for (const auto &modifier : row_data.modifiers) {
				modifier_values.push_back(Value(modifier));
			}
			native_modifiers_vec.SetValue(row_idx, Value::LIST(LogicalType::VARCHAR, std::move(modifier_values)));
		} else {
			// No native context extracted: the native STRUCT is NULL, and so is each child.
			// DuckDB reads a child directly (struct_extract, hashing), so a child left
			// valid under a NULL parent exposes uninitialised data (#416).
			native_validity.SetInvalid(row_idx);
			native_signature_type_validity.SetInvalid(row_idx);
			native_annotations_validity.SetInvalid(row_idx);
			native_parameters_vec.SetValue(row_idx, Value(native_parameters_vec.GetType()));
			native_modifiers_vec.SetValue(row_idx, Value(native_modifiers_vec.GetType()));
		}

		// Peek field
		if (row_data.has_peek) {
			auto peek_string = StringVector::AddString(output.data[5], row_data.peek);
			peek_vec[row_idx] = peek_string;
		} else {
			peek_validity.SetInvalid(row_idx);
		}

		// Input marker (#448)
		const auto &node = nodes[start_row + i];
		if (node.input_bytes >= 0) {
			CompatFlatDataMutable<int64_t>(output.data[6])[row_idx] = node.input_bytes;
			CompatFlatDataMutable<bool>(output.data[7])[row_idx] = node.peek_is_input;
		} else {
			FlatVector::SetNull(output.data[6], row_idx, true);
			FlatVector::SetNull(output.data[7], row_idx, true);
		}
	}

	output_index += collected_rows.size();
}

Value UnifiedASTBackend::CreateHierarchicalASTStruct(const ASTResult &result) {
	// Create metadata struct
	child_list_t<Value> metadata_children;
	metadata_children.push_back(make_pair("file_path", Value(result.source.file_path)));
	metadata_children.push_back(make_pair("language", Value(result.source.language)));
	Value metadata_value = Value::STRUCT(metadata_children);

	// Create nodes array with hierarchical structure
	vector<Value> node_values;
	node_values.reserve(result.nodes.size());

	for (const auto &node : result.nodes) {
		// Source Location struct - use legacy fields for now
		child_list_t<Value> source_children;
		source_children.push_back(make_pair("file_path", Value(result.source.file_path)));
		source_children.push_back(make_pair("language", Value(result.source.language)));
		source_children.push_back(make_pair("start_line", Value::UINTEGER(node.start_line)));
		source_children.push_back(make_pair("start_column", Value::UINTEGER(node.start_column)));
		source_children.push_back(make_pair("end_line", Value::UINTEGER(node.end_line)));
		source_children.push_back(make_pair("end_column", Value::UINTEGER(node.end_column)));
		Value source_value = Value::STRUCT(source_children);

		// Tree Structure struct - use legacy fields for now
		child_list_t<Value> structure_children;
		structure_children.push_back(
		    make_pair("parent_id", node.parent_index >= 0 ? Value::BIGINT(node.parent_index) : Value()));
		structure_children.push_back(make_pair("depth", Value::UINTEGER(node.node_depth)));
		structure_children.push_back(make_pair("sibling_index", Value::INTEGER(node.legacy_sibling_index)));
		structure_children.push_back(make_pair("children_count", Value::UINTEGER(node.legacy_children_count)));
		structure_children.push_back(make_pair("descendant_count", Value::UINTEGER(node.legacy_descendant_count)));
		structure_children.push_back(make_pair("scope", ScopeValue(node.scope)));
		Value structure_value = Value::STRUCT(structure_children);

		// Context Information struct (semantic information only)
		child_list_t<Value> context_children;
		context_children.push_back(make_pair("name", Value(node.name_raw)));
		context_children.push_back(make_pair("qualified_name", QualifiedNameValue(node.name_qualified_segments)));
		context_children.push_back(make_pair("semantic_type", Value::UTINYINT(node.semantic_type)));
		context_children.push_back(make_pair("flags", Value::UTINYINT(node.universal_flags)));
		Value context_value = Value::STRUCT(context_children);

		// Complete node struct with type at base level
		child_list_t<Value> node_children;
		node_children.push_back(make_pair("node_id", Value::BIGINT(node.node_id)));
		node_children.push_back(make_pair("type", Value(node.type_raw)));
		node_children.push_back(make_pair("source", source_value));
		node_children.push_back(make_pair("structure", structure_value));
		node_children.push_back(make_pair("context", context_value));
		node_children.push_back(make_pair("peek", Value(node.peek)));

		node_values.push_back(Value::STRUCT(node_children));
	}

	// Create hierarchical AST struct with proper schema
	// Get the node schema for the list
	child_list_t<LogicalType> source_location_children;
	source_location_children.push_back(make_pair("file_path", LogicalType::VARCHAR));
	source_location_children.push_back(make_pair("language", LogicalType::VARCHAR));
	source_location_children.push_back(make_pair("start_line", LogicalType::UINTEGER));
	source_location_children.push_back(make_pair("start_column", LogicalType::UINTEGER));
	source_location_children.push_back(make_pair("end_line", LogicalType::UINTEGER));
	source_location_children.push_back(make_pair("end_column", LogicalType::UINTEGER));

	child_list_t<LogicalType> tree_structure_children;
	tree_structure_children.push_back(make_pair("parent_id", LogicalType::BIGINT));
	tree_structure_children.push_back(make_pair("depth", LogicalType::UINTEGER));
	tree_structure_children.push_back(make_pair("sibling_index", LogicalType::INTEGER));
	tree_structure_children.push_back(make_pair("children_count", LogicalType::UINTEGER));
	tree_structure_children.push_back(make_pair("descendant_count", LogicalType::UINTEGER));
	tree_structure_children.push_back(make_pair("scope", ScopeColumnType()));

	child_list_t<LogicalType> context_info_children;
	context_info_children.push_back(make_pair("type", LogicalType::VARCHAR));
	context_info_children.push_back(make_pair("name", LogicalType::VARCHAR));
	context_info_children.push_back(make_pair("qualified_name", QualifiedNameColumnType()));
	context_info_children.push_back(make_pair("semantic_type", LogicalType::UTINYINT));
	context_info_children.push_back(make_pair("flags", LogicalType::UTINYINT));

	child_list_t<LogicalType> node_children;
	node_children.push_back(make_pair("node_id", LogicalType::BIGINT));
	node_children.push_back(make_pair("type", LogicalType::VARCHAR));
	node_children.push_back(make_pair("source", LogicalType::STRUCT(source_location_children)));
	node_children.push_back(make_pair("structure", LogicalType::STRUCT(tree_structure_children)));
	node_children.push_back(make_pair("context", LogicalType::STRUCT(context_info_children)));
	node_children.push_back(make_pair("peek", LogicalType::VARCHAR));

	child_list_t<Value> ast_children;
	ast_children.push_back(make_pair("nodes", Value::LIST(LogicalType::STRUCT(node_children), node_values)));
	ast_children.push_back(make_pair("metadata", metadata_value));

	return Value::STRUCT(ast_children);
}

ASTResultCollection UnifiedASTBackend::ParseFilesToASTCollection(ClientContext &context, const Value &file_path_value,
                                                                 const string &language, bool ignore_errors,
                                                                 int32_t peek_size, const string &peek_mode) {
	// Get all files that match the input pattern(s)
	vector<string> supported_extensions;
	if (language != "auto") {
		supported_extensions = ASTFileUtils::GetSupportedExtensions(language);
	}

	auto file_paths = ASTFileUtils::GetFiles(context, file_path_value, ignore_errors, supported_extensions);

	if (file_paths.empty() && !ignore_errors) {
		throw IOException("No files found matching the input pattern");
	}

	// Parse all files as separate results
	ASTResultCollection collection;

	for (const auto &file_path : file_paths) {
		try {
			// Auto-detect language if needed
			string file_language = language;
			if (language == "auto" || language.empty()) {
				file_language = ASTFileUtils::DetectLanguageFromPath(file_path);
				if (file_language == "auto") {
					if (!ignore_errors) {
						throw BinderException("Could not detect language for file: " + file_path);
					}
					continue; // Skip this file
				}
			}

			// Read file content
			auto &fs = FileSystem::GetFileSystem(context);
			if (!fs.FileExists(file_path)) {
				if (!ignore_errors) {
					throw IOException("File does not exist: " + file_path);
				}
				continue; // Skip missing files
			}

			// Read file content with the default source-size cap (legacy path has
			// no ExtractionConfig; the remaining caps apply inside ParseToASTResult)
			string content = ReadSourceFileWithCap(fs, file_path, ExtractionConfig::DEFAULT_MAX_SOURCE_BYTES);

			// Parse this file as a separate result
			auto file_result = ParseToASTResult(content, file_language, file_path, peek_size, peek_mode);

			// Add this individual result to the collection
			collection.results.push_back(std::move(file_result));

		} catch (const Exception &e) {
			if (!ignore_errors) {
				throw IOException("Failed to parse file '" + file_path + "': " + string(e.what()));
			}
			// With ignore_errors=true, continue processing other files
		}
	}

	return collection;
}

unique_ptr<ASTResult> UnifiedASTBackend::ParseSingleFileToASTResult(ClientContext &context, const string &file_path,
                                                                    const string &language, bool ignore_errors,
                                                                    int32_t peek_size, const string &peek_mode) {
	try {
		// Auto-detect language if needed
		string file_language = language;
		if (language == "auto") {
			file_language = ASTFileUtils::DetectLanguageFromPath(file_path);
			if (file_language == "auto") {
				if (!ignore_errors) {
					throw BinderException("Could not detect language for file: " + file_path);
				}
				return nullptr; // Skip this file
			}
		}

		// Read file content
		auto &fs = FileSystem::GetFileSystem(context);
		if (!fs.FileExists(file_path)) {
			if (!ignore_errors) {
				throw IOException("File does not exist: " + file_path);
			}
			return nullptr; // Skip missing files
		}

		// Read file content with the default source-size cap (legacy path has
		// no ExtractionConfig; the remaining caps apply inside ParseToASTResult)
		string content = ReadSourceFileWithCap(fs, file_path, ExtractionConfig::DEFAULT_MAX_SOURCE_BYTES);

		// Parse this file
		auto result = make_uniq<ASTResult>(ParseToASTResult(content, file_language, file_path, peek_size, peek_mode));
		return result;

	} catch (const Exception &e) {
		if (!ignore_errors) {
			throw IOException("Failed to parse file '" + file_path + "': " + string(e.what()));
		}
		return nullptr; // With ignore_errors=true, skip this file
	}
}

unique_ptr<ASTResult> UnifiedASTBackend::ParseSingleFileToASTResult(ClientContext &context, const string &file_path,
                                                                    const string &language, bool ignore_errors,
                                                                    const ExtractionConfig &config) {
	try {
		// Auto-detect language if needed
		string file_language = language;
		if (language == "auto") {
			file_language = ASTFileUtils::DetectLanguageFromPath(file_path);
			if (file_language == "auto") {
				if (!ignore_errors) {
					throw BinderException("Could not detect language for file: " + file_path);
				}
				return nullptr; // Skip this file
			}
		}

		// Read file content
		auto &fs = FileSystem::GetFileSystem(context);
		if (!fs.FileExists(file_path)) {
			if (!ignore_errors) {
				throw IOException("File does not exist: " + file_path);
			}
			return nullptr; // Skip missing files
		}

		// Read file content, enforcing the configured source-size cap up front
		string content = ReadSourceFileWithCap(fs, file_path, config.max_source_bytes);

		// Parse this file with ExtractionConfig
		auto result = make_uniq<ASTResult>(ParseToASTResult(content, file_language, file_path, config));
		return result;

	} catch (const Exception &e) {
		if (!ignore_errors) {
			throw IOException("Failed to parse file '" + file_path + "': " + string(e.what()));
		}
		return nullptr; // With ignore_errors=true, skip this file
	}
}

ASTResultCollection UnifiedASTBackend::ParseFilesToASTCollectionParallel(ClientContext &context,
                                                                         const Value &file_path_value,
                                                                         const string &language, bool ignore_errors,
                                                                         int32_t peek_size, const string &peek_mode) {
	// Get all files that match the input pattern(s)
	vector<string> supported_extensions;
	if (language != "auto") {
		supported_extensions = ASTFileUtils::GetSupportedExtensions(language);
	}

	auto file_paths = ASTFileUtils::GetFiles(context, file_path_value, ignore_errors, supported_extensions);

	if (file_paths.empty() && !ignore_errors) {
		throw IOException("No files found matching the input pattern");
	}

	// For small file counts, use sequential processing to avoid task overhead
	if (file_paths.size() <= 1) {
		return ParseFilesToASTCollection(context, file_path_value, language, ignore_errors, peek_size, peek_mode);
	}

	// Determine thread count and task distribution
	const auto num_threads = NumericCast<idx_t>(TaskScheduler::GetScheduler(context).NumberOfThreads());
	const auto files_per_task = MaxValue<idx_t>((file_paths.size() + num_threads - 1) / num_threads, 1);
	const auto num_tasks = (file_paths.size() + files_per_task - 1) / files_per_task;

	// Auto-detect language for each file if needed
	vector<string> resolved_languages;
	resolved_languages.reserve(file_paths.size());

	for (const auto &file_path : file_paths) {
		string file_language = language;
		if (language == "auto" || language.empty()) {
			file_language = ASTFileUtils::DetectLanguageFromPath(file_path);
			if (file_language == "auto") {
				if (!ignore_errors) {
					throw BinderException("Could not detect language for file: " + file_path);
				}
				file_language = "unknown"; // Will be skipped during processing
			}
		}
		resolved_languages.push_back(file_language);
	}

	// Create shared parsing state with pre-created adapters
	// For the unified backend, we'll use the traditional singleton approach for now
	// since this code path is less performance-critical than the streaming function
	unordered_map<string, unique_ptr<LanguageAdapter>> empty_adapters_map;
	ASTParsingState parsing_state(context, file_paths, resolved_languages, ignore_errors, peek_size, peek_mode,
	                              empty_adapters_map);

	// Create and schedule tasks
	TaskExecutor executor(context);
	vector<unique_ptr<ASTParsingTask>> tasks;
	tasks.reserve(num_tasks);

	for (idx_t task_idx = 0; task_idx < num_tasks; task_idx++) {
		const auto file_idx_start = task_idx * files_per_task;
		const auto file_idx_end = MinValue<idx_t>(file_idx_start + files_per_task, file_paths.size());

		auto task = make_uniq<ASTParsingTask>(executor, parsing_state, file_idx_start, file_idx_end, task_idx);
		executor.ScheduleTask(std::move(task));
	}

	// Execute all tasks and wait for completion
	executor.WorkOnTasks();

	// Report errors if any occurred (when ignore_errors=true)
	if (parsing_state.errors_encountered.load() > 0 && ignore_errors) {
		// Could log warnings about skipped files here
		// For now, silently continue as per ignore_errors=true behavior
	}

	// Collect results
	ASTResultCollection collection;
	collection.results = std::move(parsing_state.results);
	return collection;
}

void UnifiedASTBackend::ResetStructVectorState(Vector &vector) {
	// Aggressive reset pattern for nested vectors to prevent state persistence
	if (vector.GetType().id() == LogicalTypeId::STRUCT) {
		// First set the vector type
		vector.SetVectorType(VectorType::FLAT_VECTOR);

		// Get struct child vectors
		auto &entries = StructVector::GetEntries(vector);

		// Recursively reset each child vector.
		// `entries[i]` is a unique_ptr<Vector> on v1.5 and a Vector on v2.0;
		// CompatStructEntry yields the Vector& either way.
		for (idx_t i = 0; i < entries.size(); i++) {
			auto &entry = CompatStructEntry(entries[i]);

			// Always set vector type for child vectors
			entry.SetVectorType(VectorType::FLAT_VECTOR);

			if (entry.GetType().id() == LogicalTypeId::LIST) {
				// Get child vector to check its state
				auto &list_child = ListVector::GetEntry(entry);

				// Try more aggressive reset - not just size but the underlying buffer
				ListVector::SetListSize(entry, 0);

				// Force reset of the child vector data buffer completely
				list_child.SetVectorType(VectorType::FLAT_VECTOR);

				// If the list contains structs, recursively reset them
				if (list_child.GetType().id() == LogicalTypeId::STRUCT) {
					ResetStructVectorState(list_child);
				}

			} else if (entry.GetType().id() == LogicalTypeId::STRUCT) {
				// Recursively reset nested struct vectors
				ResetStructVectorState(entry);
			}
			// For simple types, ensure they're flat vectors
		}
	}
}

void CompilePrunePolicy(const string &policy_name, ExtractionConfig &config) {
	config.has_prune = true;
	if (policy_name == "syntax") {
		config.prune_flag_mask |= ASTNodeFlags::IS_SYNTAX_ONLY;
	} else if (policy_name == "comments") {
		config.prune_type_filters.push_back({0xFC, SemanticTypes::METADATA_COMMENT, false});
	} else if (policy_name == "literals") {
		config.prune_type_filters.push_back({0xF0, SemanticTypes::LITERAL, true});
	} else if (policy_name == "imports") {
		config.prune_type_filters.push_back({0xF0, SemanticTypes::EXTERNAL, true});
	} else if (policy_name == "types") {
		config.prune_type_filters.push_back({0xF0, SemanticTypes::TYPE, true});
	} else if (policy_name == "punctuation") {
		config.prune_type_filters.push_back({0xFC, SemanticTypes::PARSER_PUNCTUATION, false});
	} else if (policy_name == "unnamed") {
		config.prune_unnamed = true;
	} else if (policy_name == "leaves") {
		config.prune_leaves = true;
	} else if (policy_name == "internal") {
		config.prune_internal = true;
	} else {
		throw BinderException("Unknown prune policy: '" + policy_name +
		                      "'. Valid policies: syntax, comments, literals, imports, types, "
		                      "punctuation, unnamed, leaves, internal");
	}
}

} // namespace duckdb
