#include "unparse_rules.hpp"
#include "duckdb_compat.hpp"
#include "function_doc_helper.hpp"
#include <unordered_map>

namespace duckdb {

static std::vector<UnparseRule> InitUniversalRules() {
	std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "language_configs/unparse/universal_unparse.def"
#undef DEF_UNPARSE_RULE
	return rules;
}

const std::vector<UnparseRule> &GetUniversalUnparseRules() {
	static const std::vector<UnparseRule> universal = InitUniversalRules();
	return universal;
}

static std::unordered_map<std::string, std::vector<UnparseRule>> InitLanguageRules() {
	std::unordered_map<std::string, std::vector<UnparseRule>> map;

	// Python
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/python/python_unparse.def"
#undef DEF_UNPARSE_RULE
		map["py"] = rules;
		map["python"] = std::move(rules);
	}

	// JavaScript
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/javascript/javascript_unparse.def"
#undef DEF_UNPARSE_RULE
		map["js"] = rules;
		map["javascript"] = std::move(rules);
	}

	// TypeScript
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/typescript/typescript_unparse.def"
#undef DEF_UNPARSE_RULE
		map["ts"] = rules;
		// tsx is TypeScript's adapter with tree-sitter-typescript's tsx grammar, so it
		// needs TypeScript's layout rules. This table is keyed by the language STRING,
		// which TSXAdapter's trait and virtual delegation does not reach: without this
		// line ast_unparse_rules('tsx') returns the universal set alone -- the same
		// answer an unknown language gets. Copy before the move below.
		map["tsx"] = rules;
		map["typescript"] = std::move(rules);
	}

	// C
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/c/c_unparse.def"
#undef DEF_UNPARSE_RULE
		map["c"] = std::move(rules);
	}

	// C++
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/cpp/cpp_unparse.def"
#undef DEF_UNPARSE_RULE
		map["c++"] = rules;
		map["cc"] = rules;
		map["cxx"] = rules;
		map["cpp"] = std::move(rules);
	}

	// Go
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/go/go_unparse.def"
#undef DEF_UNPARSE_RULE
		map["go"] = std::move(rules);
	}

	// Rust
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/rust/rust_unparse.def"
#undef DEF_UNPARSE_RULE
		map["rs"] = rules;
		map["rust"] = std::move(rules);
	}

	// Java
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/java/java_unparse.def"
#undef DEF_UNPARSE_RULE
		map["java"] = std::move(rules);
	}

	// Ruby
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/ruby/ruby_unparse.def"
#undef DEF_UNPARSE_RULE
		map["rb"] = rules;
		map["ruby"] = std::move(rules);
	}

	// Bash
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/bash/bash_unparse.def"
#undef DEF_UNPARSE_RULE
		map["sh"] = rules;
		map["shell"] = rules;
		map["bash"] = std::move(rules);
	}

	// C#
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/csharp/csharp_unparse.def"
#undef DEF_UNPARSE_RULE
		map["c#"] = rules;
		map["cs"] = rules;
		map["csharp"] = std::move(rules);
	}

	// CSS
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/css/css_unparse.def"
#undef DEF_UNPARSE_RULE
		map["css"] = std::move(rules);
	}

	// Dart
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/dart/dart_unparse.def"
#undef DEF_UNPARSE_RULE
		map["dart"] = std::move(rules);
	}

	// F#
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/fsharp/fsharp_unparse.def"
#undef DEF_UNPARSE_RULE
		map["f#"] = rules;
		map["fs"] = rules;
		map["fsharp"] = std::move(rules);
	}

	// GraphQL
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/graphql/graphql_unparse.def"
#undef DEF_UNPARSE_RULE
		map["gql"] = rules;
		map["graphql"] = std::move(rules);
	}

	// Haskell
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/haskell/haskell_unparse.def"
#undef DEF_UNPARSE_RULE
		map["hs"] = rules;
		map["haskell"] = std::move(rules);
	}

	// HCL / Terraform
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/hcl/hcl_unparse.def"
#undef DEF_UNPARSE_RULE
		map["tf"] = rules;
		map["terraform"] = rules;
		map["hcl"] = std::move(rules);
	}

	// HTML
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/html/html_unparse.def"
#undef DEF_UNPARSE_RULE
		map["htm"] = rules;
		map["html"] = std::move(rules);
	}

	// JSON
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/json/json_unparse.def"
#undef DEF_UNPARSE_RULE
		map["json"] = std::move(rules);
	}

	// Julia
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/julia/julia_unparse.def"
#undef DEF_UNPARSE_RULE
		map["jl"] = rules;
		map["julia"] = std::move(rules);
	}

	// Kotlin
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/kotlin/kotlin_unparse.def"
#undef DEF_UNPARSE_RULE
		map["kt"] = rules;
		map["kotlin"] = std::move(rules);
	}

	// Lua
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/lua/lua_unparse.def"
#undef DEF_UNPARSE_RULE
		map["lua"] = std::move(rules);
	}

	// Markdown
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/markdown/markdown_unparse.def"
#undef DEF_UNPARSE_RULE
		map["md"] = rules;
		map["markdown"] = std::move(rules);
	}

	// PHP
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/php/php_unparse.def"
#undef DEF_UNPARSE_RULE
		map["php"] = std::move(rules);
	}

	// R
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/r/r_unparse.def"
#undef DEF_UNPARSE_RULE
		map["r"] = std::move(rules);
	}

	// Scala
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/scala/scala_unparse.def"
#undef DEF_UNPARSE_RULE
		map["scala"] = std::move(rules);
	}

	// Swift
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/swift/swift_unparse.def"
#undef DEF_UNPARSE_RULE
		map["swift"] = std::move(rules);
	}

	// TOML
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/toml/toml_unparse.def"
#undef DEF_UNPARSE_RULE
		map["toml"] = std::move(rules);
	}

	// YAML
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/yaml/yaml_unparse.def"
#undef DEF_UNPARSE_RULE
		map["yml"] = rules;
		map["yaml"] = std::move(rules);
	}

	// Zig
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/zig/zig_unparse.def"
#undef DEF_UNPARSE_RULE
		map["zig"] = std::move(rules);
	}

	// Blood
	{
		std::vector<UnparseRule> rules;
#define DEF_UNPARSE_RULE(kind, target, int_arg, str_arg) rules.emplace_back(kind, target, int_arg, str_arg);
#include "../languages/blood/blood_unparse.def"
#undef DEF_UNPARSE_RULE
		map["blood"] = std::move(rules);
	}

	return map;
}

std::vector<UnparseRule> GetLanguageUnparseRules(const std::string &language) {
	static const auto lang_map = InitLanguageRules();
	auto it = lang_map.find(language);
	if (it != lang_map.end()) {
		return it->second;
	}
	return {};
}

static const std::vector<std::string> &GetCanonicalLanguages() {
	static const std::vector<std::string> canonical_langs = {
	    "bash",  "blood",   "c",       "cpp",      "csharp", "css",        "dart",       "fsharp",
	    "go",    "graphql", "haskell", "hcl",      "html",   "java",       "javascript", "json",
	    "julia", "kotlin",  "lua",     "markdown", "php",    "python",     "r",          "ruby",
	    "rust",  "scala",   "swift",   "toml",     "tsx",    "typescript", "yaml",       "zig"};
	return canonical_langs;
}

std::vector<std::pair<std::string, UnparseRule>> GetAllUnparseRules() {
	std::vector<std::pair<std::string, UnparseRule>> all;
	for (const auto &rule : GetUniversalUnparseRules()) {
		all.emplace_back("*", rule);
	}
	static const auto lang_map = InitLanguageRules();
	for (const auto &lang : GetCanonicalLanguages()) {
		auto it = lang_map.find(lang);
		if (it != lang_map.end()) {
			for (const auto &rule : it->second) {
				all.emplace_back(lang, rule);
			}
		}
	}
	return all;
}

static void SetOrAppendRule(std::vector<UnparseRule> &rules, UnparseRuleKind kind, const std::string &target,
                            int64_t int_arg = 0, const std::string &str_arg = "") {
	for (auto &r : rules) {
		if (r.kind == kind && r.target == target) {
			r.int_arg = int_arg;
			r.str_arg = str_arg;
			return;
		}
	}
	rules.emplace_back(kind, target, int_arg, str_arg);
}

std::vector<UnparseRule> GetLanguagePresetUnparseRules(const std::string &language, const std::string &preset) {
	std::vector<UnparseRule> rules = GetLanguageUnparseRules(language);
	std::string p = StringUtil::Lower(preset);

	if (p.empty() || p == "default" || p == "standard") {
		return rules;
	}

	if (p == "2spaces" || p == "2-space" || p == "2space") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "  ");
	} else if (p == "4spaces" || p == "4-space" || p == "4space") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "    ");
	} else if (p == "tabs" || p == "tab") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "\t");
	} else if (p == "gofmt") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "\t");
	} else if (p == "pep8" || p == "black") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "    ");
		SetOrAppendRule(rules, UnparseRuleKind::LINES_BEFORE, "class_definition", 2);
		SetOrAppendRule(rules, UnparseRuleKind::LINES_BEFORE, "function_definition", 2);
	} else if (p == "prettier") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "  ");
	} else if (p == "rustfmt") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "    ");
	} else if (p == "llvm" || p == "google") {
		SetOrAppendRule(rules, UnparseRuleKind::INDENT_STRING, "*", 0, "  ");
	}

	return rules;
}

// Table function Bind Data
struct UnparseRulesBindData : public TableFunctionData {
	string language_filter; // empty = all languages
	string preset_filter;   // empty = default
};

// Table function Global State
struct UnparseRulesGlobalState : public GlobalTableFunctionState {
	std::vector<std::pair<std::string, UnparseRule>> rules;
	idx_t offset = 0;
};

static unique_ptr<FunctionData> UnparseRulesBind(ClientContext &context, TableFunctionBindInput &input,
                                                 vector<LogicalType> &return_types, vector<CompatName> &names) {
	names.emplace_back("language");
	return_types.emplace_back(LogicalType::VARCHAR);

	names.emplace_back("rule");
	return_types.emplace_back(LogicalType::VARCHAR);

	names.emplace_back("target");
	return_types.emplace_back(LogicalType::VARCHAR);

	names.emplace_back("int_arg");
	return_types.emplace_back(LogicalType::BIGINT);

	names.emplace_back("str_arg");
	return_types.emplace_back(LogicalType::VARCHAR);

	auto bind_data = make_uniq<UnparseRulesBindData>();
	if (input.inputs.size() >= 1 && !input.inputs[0].IsNull()) {
		bind_data->language_filter = StringValue::Get(input.inputs[0]);
	}
	if (input.inputs.size() >= 2 && !input.inputs[1].IsNull()) {
		bind_data->preset_filter = StringValue::Get(input.inputs[1]);
	}
	return std::move(bind_data);
}

static unique_ptr<GlobalTableFunctionState> UnparseRulesInit(ClientContext &context, TableFunctionInitInput &input) {
	auto result = make_uniq<UnparseRulesGlobalState>();
	const auto &bind_data = input.bind_data->Cast<UnparseRulesBindData>();

	if (!bind_data.language_filter.empty()) {
		for (const auto &rule : GetUniversalUnparseRules()) {
			result->rules.emplace_back("*", rule);
		}
		if (!bind_data.preset_filter.empty()) {
			for (const auto &rule : GetLanguagePresetUnparseRules(bind_data.language_filter, bind_data.preset_filter)) {
				result->rules.emplace_back(bind_data.language_filter, rule);
			}
		} else {
			for (const auto &rule : GetLanguageUnparseRules(bind_data.language_filter)) {
				result->rules.emplace_back(bind_data.language_filter, rule);
			}
		}
	} else if (!bind_data.preset_filter.empty()) {
		for (const auto &rule : GetUniversalUnparseRules()) {
			result->rules.emplace_back("*", rule);
		}
		for (const auto &lang : GetCanonicalLanguages()) {
			for (const auto &rule : GetLanguagePresetUnparseRules(lang, bind_data.preset_filter)) {
				result->rules.emplace_back(lang, rule);
			}
		}
	} else {
		result->rules = GetAllUnparseRules();
	}
	return std::move(result);
}

static void UnparseRulesFunction(ClientContext &context, TableFunctionInput &data_p, DataChunk &output) {
	auto &data = data_p.global_state->Cast<UnparseRulesGlobalState>();
	idx_t count = 0;

	while (data.offset < data.rules.size() && count < STANDARD_VECTOR_SIZE) {
		const auto &entry = data.rules[data.offset++];
		const auto &lang = entry.first;
		const auto &rule = entry.second;

		output.SetValue(0, count, Value(lang));
		output.SetValue(1, count, Value(UnparseRuleKindToString(rule.kind)));
		output.SetValue(2, count, Value(rule.target));
		output.SetValue(3, count, Value::BIGINT(rule.int_arg));
		output.SetValue(4, count, Value(rule.str_arg));
		count++;
	}

	CompatSetOutputCardinality(output, count);
}

void RegisterUnparseRulesFunction(ExtensionLoader &loader) {
	TableFunctionSet unparse_rules_set("ast_unparse_rules");
	TableFunction unparse_rules_all("ast_unparse_rules", {}, UnparseRulesFunction, UnparseRulesBind, UnparseRulesInit);
	unparse_rules_set.AddFunction(unparse_rules_all);
	TableFunction unparse_rules_lang("ast_unparse_rules", {LogicalType::VARCHAR}, UnparseRulesFunction,
	                                 UnparseRulesBind, UnparseRulesInit);
	unparse_rules_set.AddFunction(unparse_rules_lang);
	TableFunction unparse_rules_preset("ast_unparse_rules", {LogicalType::VARCHAR, LogicalType::VARCHAR},
	                                   UnparseRulesFunction, UnparseRulesBind, UnparseRulesInit);
	unparse_rules_set.AddFunction(unparse_rules_preset);

	RegisterDocumentedTableFunctionSet(
	    loader, unparse_rules_set, "Return active unparse layout and spacing rules.",
	    {{}, {"language"}, {"language", "preset"}},
	    {"SELECT * FROM ast_unparse_rules()", "SELECT * FROM ast_unparse_rules('python')",
	     "SELECT * FROM ast_unparse_rules('python', 'black')", "SELECT * FROM ast_unparse_rules('go', 'gofmt')"},
	    {"sitting_duck", "unparse"});
}

} // namespace duckdb
