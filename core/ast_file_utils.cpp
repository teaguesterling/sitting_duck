#include "ast_file_utils.hpp"
#include "language_adapter.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/string_util.hpp"
#include "duckdb/common/file_system.hpp"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace duckdb {

// Static mapping of file extensions to languages, covering every language
// sitting_duck can be built with. Lookups go through the accessors below,
// which filter these tables against the adapter registry once, so a language
// compiled out via -DSITTING_DUCK_LANGUAGES behaves exactly like a language
// sitting_duck never heard of: extension detection misses and glob expansion
// has no extensions to match. In the default (all languages) build the
// filtered tables are identical to these.
static const std::unordered_map<string, string> EXTENSION_TO_LANGUAGE = {
    {"cpp", "cpp"},
    {"cc", "cpp"},
    {"cxx", "cpp"},
    {"c++", "cpp"},
    {"hpp", "cpp"},
    {"hh", "cpp"},
    {"hxx", "cpp"},
    {"h++", "cpp"},
    {"c", "c"},
    {"h", "c"},
    {"py", "python"},
    {"pyi", "python"},
    {"pyw", "python"},
    {"js", "javascript"},
    {"jsx", "javascript"},
    {"mjs", "javascript"},
    {"ts", "typescript"},
    {"tsx", "tsx"},
    {"go", "go"},
    {"rb", "ruby"},
    {"ruby", "ruby"},
    {"sql", "sql"},
    {"rs", "rust"},
    {"rlib", "rust"},
    {"md", "markdown"},
    {"markdown", "markdown"},
    {"java", "java"},
    // PHP enabled - scanner dependency resolved
    {"php", "php"},
    {"php3", "php"},
    {"php4", "php"},
    {"php5", "php"},
    {"phtml", "php"},
    {"html", "html"},
    {"htm", "html"},
    {"css", "css"},
    {"json", "json"},
    // YAML grammar has complex self-modifying structure incompatible with tree-sitter CLI
    {"yaml", "yaml"}, {"yml", "yaml"},
    {"sh", "bash"},
    {"bash", "bash"},
    {"zsh", "bash"},
    {"swift", "swift"},
    {"r", "r"},
    {"R", "r"},
    {"kt", "kotlin"},
    {"kts", "kotlin"},
    {"cs", "csharp"},
    {"lua", "lua"},
    {"hcl", "hcl"},
    {"tf", "hcl"},
    {"tfvars", "hcl"},
    {"graphql", "graphql"},
    {"gql", "graphql"},
    {"toml", "toml"},
    {"zig", "zig"},
    {"dart", "dart"},
    {"blood", "blood"}};

// Static mapping of languages to their supported extensions
static const std::unordered_map<string, vector<string>> LANGUAGE_TO_EXTENSIONS = {
    {"cpp", {"cpp", "cc", "cxx", "c++", "hpp", "hh", "hxx", "h++"}},
    {"c", {"c", "h"}},
    {"python", {"py", "pyi", "pyw"}},
    {"javascript", {"js", "jsx", "mjs"}},
    {"typescript", {"ts"}},
    {"tsx", {"tsx"}},
    {"go", {"go"}},
    {"ruby", {"rb", "ruby"}},
    {"sql", {"sql"}},
    {"rust", {"rs", "rlib"}},
    {"markdown", {"md", "markdown"}},
    {"java", {"java"}},
    {"php", {"php", "php3", "php4", "php5", "phtml"}}, // Enabled
    {"html", {"html", "htm"}},
    {"css", {"css"}},
    {"json", {"json"}},
    // YAML grammar has complex self-modifying structure incompatible with tree-sitter CLI
    {"yaml", {"yaml", "yml"}},
    {"bash", {"sh", "bash", "zsh"}},
    {"swift", {"swift"}},
    {"r", {"r", "R"}},
    {"kotlin", {"kt", "kts"}},
    {"csharp", {"cs"}},
    {"lua", {"lua"}},
    {"hcl", {"hcl", "tf", "tfvars"}},
    {"graphql", {"graphql", "gql"}},
    {"toml", {"toml"}},
    {"zig", {"zig"}},
    {"dart", {"dart"}},
    {"blood", {"blood"}}};

// Built-in languages actually compiled into this build. The built-in set is
// fixed once LanguageAdapterRegistry is constructed, so caching it here is safe.
// GetBuiltinLanguages() excludes runtime-registered dynamic languages, so this
// snapshot stays correct even if the first call happens after register_language()
// has run: a dynamic language must not leak the static extension entries of a
// compiled-out built-in that shares its name. Dynamic languages extend detection
// through the registry's own maps, not these static tables.
static const std::unordered_set<string> &GetCompiledLanguages() {
	static const std::unordered_set<string> compiled = [] {
		auto languages = LanguageAdapterRegistry::GetInstance().GetBuiltinLanguages();
		return std::unordered_set<string>(languages.begin(), languages.end());
	}();
	return compiled;
}

static const std::unordered_map<string, string> &GetExtensionToLanguageMap() {
	static const std::unordered_map<string, string> filtered = [] {
		const auto &compiled = GetCompiledLanguages();
		std::unordered_map<string, string> result;
		for (const auto &entry : EXTENSION_TO_LANGUAGE) {
			if (compiled.count(entry.second)) {
				result.insert(entry);
			}
		}
		return result;
	}();
	return filtered;
}

static const std::unordered_map<string, vector<string>> &GetLanguageToExtensionsMap() {
	static const std::unordered_map<string, vector<string>> filtered = [] {
		const auto &compiled = GetCompiledLanguages();
		std::unordered_map<string, vector<string>> result;
		for (const auto &entry : LANGUAGE_TO_EXTENSIONS) {
			if (compiled.count(entry.first)) {
				result.insert(entry);
			}
		}
		return result;
	}();
	return filtered;
}

vector<string> ASTFileUtils::GetFiles(ClientContext &context, const Value &path_value, bool ignore_errors,
                                      const vector<string> &supported_extensions) {
	vector<string> result;

	// Helper lambda to handle individual file paths
	auto processPath = [&](const string &file_path) {
		auto files = ProcessSinglePath(context, file_path, supported_extensions, ignore_errors);
		result.insert(result.end(), files.begin(), files.end());
	};

	// Handle list of files
	if (path_value.type().id() == LogicalTypeId::LIST) {
		auto &file_list = ListValue::GetChildren(path_value);
		for (auto &file_value : file_list) {
			if (file_value.type().id() == LogicalTypeId::VARCHAR) {
				processPath(file_value.ToString());
			} else {
				throw BinderException("File list must contain string values");
			}
		}
		// Handle string path (file, glob pattern, or directory)
	} else if (path_value.type().id() == LogicalTypeId::VARCHAR) {
		processPath(path_value.ToString());
		// Handle invalid types
	} else {
		throw BinderException("File path must be a string or list of strings");
	}

	return result;
}

vector<string> ASTFileUtils::ProcessSinglePath(ClientContext &context, const string &path,
                                               const vector<string> &supported_extensions, bool ignore_errors) {
	auto &fs = FileSystem::GetFileSystem(context);
	vector<string> result;

	// A file named directly (not a glob match) with an explicit language: keep it when its suffix is
	// supported, or when the suffix names no known language (none, or unrecognized). A suffix that
	// belongs to another language still excludes it. Issue #427.
	auto IsNamedFileWanted = [&](const string &named, const vector<string> &exts) {
		return IsFileExtensionSupported(named, exts) || DetectLanguageFromPath(named) == "auto";
	};

	// URI paths (e.g., "git://file.py@HEAD") are passed through directly
	// to let DuckDB's virtual filesystem handle them without local fs checks
	if (HasURIScheme(path)) {
		if (supported_extensions.empty() || IsNamedFileWanted(path, supported_extensions)) {
			result.push_back(path);
		}
		return result;
	}

	// Single file
	if (fs.FileExists(path)) {
		// An explicitly named file is kept unless its suffix names a different language (#427)
		if (supported_extensions.empty() || IsNamedFileWanted(path, supported_extensions)) {
			result.push_back(path);
		}
		// Single directory
	} else if (fs.DirectoryExists(path)) {
		// Get all supported files in directory
		if (supported_extensions.empty()) {
			// If no extensions specified, get all files (this might be too broad)
			auto all_files = GetGlobFiles(context, fs.JoinPath(path, "*"), supported_extensions);
			result.insert(result.end(), all_files.begin(), all_files.end());
		} else {
			// Get files for each supported extension
			for (const auto &ext : supported_extensions) {
				auto pattern = fs.JoinPath(path, "*." + ext);
				auto ext_files = GetGlobFiles(context, pattern, supported_extensions);
				result.insert(result.end(), ext_files.begin(), ext_files.end());
			}
		}
		// Glob pattern
	} else if (fs.HasGlob(path)) {
		auto glob_files = GetGlobFiles(context, path, supported_extensions);
		result.insert(result.end(), glob_files.begin(), glob_files.end());
		// Don't fail if ignore_errors is true
	} else if (!ignore_errors) {
		throw IOException("File or directory does not exist: " + path);
	}

	return result;
}

vector<string> ASTFileUtils::GetGlobFiles(ClientContext &context, const string &pattern,
                                          const vector<string> &supported_extensions) {
	auto &fs = FileSystem::GetFileSystem(context);
	vector<string> result;

	// Given a glob path, add any file results (ignoring directories)
	auto globFileResults = [&result, &fs, &supported_extensions](const string &glob_path) {
		for (auto &file : fs.Glob(glob_path)) {
			if (!fs.DirectoryExists(file.path)) {
				// Check if file extension is supported
				if (supported_extensions.empty() || IsFileExtensionSupported(file.path, supported_extensions)) {
					result.push_back(file.path);
				}
			}
		}
	};

	// Check if it's already a glob pattern
	if (fs.HasGlob(pattern)) {
		globFileResults(pattern);
	} else if (fs.DirectoryExists(pattern)) {
		// If it's a directory, look for supported files inside
		if (supported_extensions.empty()) {
			globFileResults(fs.JoinPath(pattern, "*"));
		} else {
			for (const auto &ext : supported_extensions) {
				globFileResults(fs.JoinPath(pattern, "*." + ext));
			}
		}
	} else {
		// If it's not a directory or glob, pass it through as is
		if (supported_extensions.empty() || IsFileExtensionSupported(pattern, supported_extensions)) {
			result.push_back(pattern);
		}
	}

	return result;
}

string ASTFileUtils::ReadFileToString(FileSystem &fs, const string &path, int64_t max_bytes) {
	auto handle = fs.OpenFile(path, FileFlags::FILE_FLAGS_READ);
	auto size = fs.GetFileSize(*handle);
	// Refuse BEFORE allocating, so an oversized file never reaches memory.
	if (max_bytes > 0 && size > max_bytes) {
		throw InvalidInputException("Refusing to read '%s': file is %llu bytes, which exceeds max_bytes (%llu)", path,
		                            static_cast<uint64_t>(size), static_cast<uint64_t>(max_bytes));
	}
	string content;
	content.resize(size);
	// FileSystem::Read performs a single read() that may return short; loop
	// until every byte is in, and fail loudly instead of returning a
	// NUL-padded tail.
	idx_t total_read = 0;
	while (total_read < static_cast<idx_t>(size)) {
		auto bytes_read = fs.Read(*handle, (void *)(content.data() + total_read), size - total_read);
		if (bytes_read <= 0) {
			throw IOException("Unexpected end of file while reading '%s': got %llu of %llu bytes", path,
			                  static_cast<uint64_t>(total_read), static_cast<uint64_t>(size));
		}
		total_read += static_cast<idx_t>(bytes_read);
	}
	return content;
}

bool ASTFileUtils::HasURIScheme(const string &path) {
	auto scheme_pos = path.find("://");
	if (scheme_pos == string::npos || scheme_pos == 0) {
		return false;
	}
	// Verify the scheme contains only valid characters (letters, digits, +, -, .)
	for (size_t i = 0; i < scheme_pos; i++) {
		char c = path[i];
		if (!std::isalnum(c) && c != '+' && c != '-' && c != '.') {
			return false;
		}
	}
	return true;
}

string ASTFileUtils::GetBarePathForExtension(const string &path) {
	string bare = path;

	// Strip URI scheme (e.g., "git://")
	auto scheme_pos = bare.find("://");
	if (scheme_pos != string::npos && HasURIScheme(bare)) {
		bare = bare.substr(scheme_pos + 3);
	}

	// Strip leading "./" if present
	if (bare.size() >= 2 && bare[0] == '.' && bare[1] == '/') {
		bare = bare.substr(2);
	}

	// Strip @rev suffix (e.g., "@HEAD", "@HEAD~15", "@abc123")
	// Only strip if the @ comes after the last dot (i.e., it's after the extension)
	auto last_dot = bare.find_last_of('.');
	if (last_dot != string::npos) {
		auto at_pos = bare.find('@', last_dot);
		if (at_pos != string::npos) {
			bare = bare.substr(0, at_pos);
		}
	}

	return bare;
}

string ASTFileUtils::DetectLanguageFromPath(const string &file_path) {
	// Use bare path for extension extraction (handles URIs with @rev suffixes)
	string bare_path = GetBarePathForExtension(file_path);

	// Extract file extension
	auto last_dot = bare_path.find_last_of('.');
	if (last_dot == string::npos) {
		return "auto"; // No extension found
	}

	string extension = bare_path.substr(last_dot + 1);

	// Convert to lowercase for case-insensitive matching
	std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);

	// Look up the language (compiled-in languages only)
	auto builtin = GetBuiltinLanguageForExtension(extension);
	if (!builtin.empty()) {
		return builtin;
	}

	// Runtime-registered languages
	auto dynamic_language = LanguageAdapterRegistry::GetInstance().FindDynamicLanguageForExtension(extension);
	if (!dynamic_language.empty()) {
		return dynamic_language;
	}

	return "auto"; // Extension not recognized
}

string ASTFileUtils::GetBuiltinLanguageForExtension(const string &extension) {
	// Filtered map: a language compiled out via -DSITTING_DUCK_LANGUAGES is absent
	// here, so its extensions read as unrecognized rather than built-in.
	const auto &extension_map = GetExtensionToLanguageMap();
	auto it = extension_map.find(extension);
	return it != extension_map.end() ? it->second : "";
}

bool ASTFileUtils::IsFileTypeSupported(const string &file_path, const string &language) {
	auto detected_language = DetectLanguageFromPath(file_path);
	return detected_language == language;
}

vector<string> ASTFileUtils::GetSupportedExtensions(const string &language) {
	const auto &language_map = GetLanguageToExtensionsMap();
	auto it = language_map.find(language);
	if (it != language_map.end()) {
		return it->second;
	}
	// Runtime-registered languages (empty if the language is not registered)
	auto info = LanguageAdapterRegistry::GetInstance().GetDynamicLanguageInfo(language);
	return info ? info->extensions : vector<string>();
}

// Helper function to check if a file extension is in the supported list
bool ASTFileUtils::IsFileExtensionSupported(const string &file_path, const vector<string> &supported_extensions) {
	// Use bare path for extension extraction (handles URIs with @rev suffixes)
	string bare_path = GetBarePathForExtension(file_path);

	// Extract file extension
	auto last_dot = bare_path.find_last_of('.');
	if (last_dot == string::npos) {
		return false; // No extension found
	}

	string extension = bare_path.substr(last_dot + 1);

	// Convert to lowercase for case-insensitive matching
	std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);

	// Check if extension is in the supported list
	return std::find(supported_extensions.begin(), supported_extensions.end(), extension) != supported_extensions.end();
}

// New overload for multiple patterns (DuckDB-consistent glob array support)
vector<string> ASTFileUtils::GetFiles(ClientContext &context, const vector<string> &patterns, bool ignore_errors,
                                      const vector<string> &supported_extensions) {
	vector<string> all_files;

	// Process each pattern and collect files
	for (const auto &pattern : patterns) {
		try {
			auto pattern_files = ProcessSinglePath(context, pattern, supported_extensions, ignore_errors);
			all_files.insert(all_files.end(), pattern_files.begin(), pattern_files.end());
		} catch (const Exception &e) {
			if (!ignore_errors) {
				throw IOException("Failed to process pattern '" + pattern + "': " + string(e.what()));
			}
			// With ignore_errors=true, continue processing other patterns
		}
	}

	// Sort for consistent ordering (following DuckDB conventions)
	std::sort(all_files.begin(), all_files.end());

	// Remove duplicates (files may match multiple patterns)
	all_files.erase(std::unique(all_files.begin(), all_files.end()), all_files.end());

	return all_files;
}

} // namespace duckdb
