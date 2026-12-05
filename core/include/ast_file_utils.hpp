#pragma once

#include "duckdb.hpp"
#include "duckdb/common/file_system.hpp"
#include "duckdb/main/client_context.hpp"

namespace duckdb {

/**
 * @brief Utility class for handling file operations in AST functions
 *
 * Supports single files, file lists, glob patterns, and directories.
 * Based on the patterns used in the duckdb_yaml extension.
 */
class ASTFileUtils {
public:
	/**
	 * @brief Get files from a Value (which can be a string or list of strings)
	 *
	 * @param context Client context for file operations
	 * @param path_value The input value containing file path(s)
	 * @param ignore_errors Whether to ignore missing files
	 * @param supported_extensions List of supported file extensions (e.g., {"cpp", "hpp", "py"})
	 * @return vector<string> List of resolved file paths
	 */
	static vector<string> GetFiles(ClientContext &context, const Value &path_value, bool ignore_errors = false,
	                               const vector<string> &supported_extensions = {});

	/**
	 * @brief Get files from multiple patterns
	 *
	 * @param context Client context for file operations
	 * @param patterns Vector of file patterns/paths to process
	 * @param ignore_errors Whether to ignore missing files
	 * @param supported_extensions List of supported file extensions (e.g., {"cpp", "hpp", "py"})
	 * @return vector<string> List of resolved file paths (sorted and deduplicated)
	 */
	static vector<string> GetFiles(ClientContext &context, const vector<string> &patterns, bool ignore_errors = false,
	                               const vector<string> &supported_extensions = {});

	/**
	 * @brief Get files from a glob pattern
	 *
	 * @param context Client context for file operations
	 * @param pattern Glob pattern to match files
	 * @param supported_extensions List of supported file extensions
	 * @return vector<string> List of matching file paths
	 */
	static vector<string> GetGlobFiles(ClientContext &context, const string &pattern,
	                                   const vector<string> &supported_extensions = {});

	/**
	 * @brief Auto-detect language from file extension
	 *
	 * Handles URI paths like "git://path/to/file.py@HEAD" by stripping
	 * the scheme prefix and @rev suffix before extracting the extension.
	 *
	 * @param file_path Path to the file (may be a URI)
	 * @return string Language identifier or "auto" if not detected
	 */
	static string DetectLanguageFromPath(const string &file_path);

	/**
	 * @brief Look up the built-in language for a file extension
	 *
	 * Consults only the static extension map, never runtime registrations.
	 *
	 * @param extension Extension without a leading dot, lowercased
	 * @return string Built-in language identifier or "" if none
	 */
	static string GetBuiltinLanguageForExtension(const string &extension);

	/**
	 * @brief Read an entire file into a string
	 *
	 * Loops until all bytes are consumed and errors on premature EOF, so a
	 * short read from the filesystem cannot silently truncate the content.
	 *
	 * The size is taken once, from the open handle, and the read stops there:
	 * with max_bytes set, no more than max_bytes are ever allocated, even if
	 * the file grows while it is read.
	 *
	 * @param fs Filesystem to read through
	 * @param path Path to the file
	 * @param max_bytes Refuse (InvalidInputException) a file larger than this;
	 *                  0 or negative means no limit
	 * @return string Complete file content
	 */
	static string ReadFileToString(FileSystem &fs, const string &path, int64_t max_bytes = 0);

	/**
	 * @brief Check if a path has a URI scheme (e.g., "git://", "s3://", "http://")
	 *
	 * @param path Path to check
	 * @return bool True if the path starts with a scheme followed by "://"
	 */
	static bool HasURIScheme(const string &path);

	/**
	 * @brief Extract the bare file path from a URI for extension detection
	 *
	 * Strips URI scheme prefix and @rev suffix:
	 *   "git://./path/to/file.py@HEAD~3" → "path/to/file.py"
	 *   "s3://bucket/file.js" → "bucket/file.js"
	 *   "path/to/file.py" → "path/to/file.py" (unchanged)
	 *
	 * @param path Path or URI to process
	 * @return string Bare path suitable for extension extraction
	 */
	static string GetBarePathForExtension(const string &path);

	/**
	 * @brief Check if a file extension is supported for a given language
	 *
	 * @param file_path Path to the file
	 * @param language Language to check against
	 * @return bool True if the file extension matches the language
	 */
	static bool IsFileTypeSupported(const string &file_path, const string &language);

	/**
	 * @brief Get all supported extensions for a language
	 *
	 * @param language Language identifier
	 * @return vector<string> List of supported extensions (without dots)
	 */
	static vector<string> GetSupportedExtensions(const string &language);

private:
	/**
	 * @brief Process a single path (file, directory, or glob pattern)
	 *
	 * @param context Client context for file operations
	 * @param path Single path to process
	 * @param supported_extensions List of supported file extensions
	 * @param ignore_errors Whether to ignore missing files
	 * @return vector<string> List of matching files
	 */
	static vector<string> ProcessSinglePath(ClientContext &context, const string &path,
	                                        const vector<string> &supported_extensions, bool ignore_errors);

	/**
	 * @brief Check if a file extension is in the supported extensions list
	 *
	 * @param file_path Path to the file
	 * @param supported_extensions List of supported extensions
	 * @return bool True if the extension is supported
	 */
	static bool IsFileExtensionSupported(const string &file_path, const vector<string> &supported_extensions);
};

} // namespace duckdb
