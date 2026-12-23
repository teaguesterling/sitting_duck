// Checks 1-14 of ast_select_from's selector_guard, on the SelectorModel.
//
// Each function below follows one *_validation CTE of css_selectors.sql, and its comment
// names the CTE. The messages are copied from the macro. test/sql/ast_select_from_bind.test
// runs one bad selector per check through the legacy macro and through the C++ checks, and
// scripts/ compares the two message lines byte for byte.
//
// SQL details that the checks keep:
//   * format() returns NULL if one argument is NULL. A check whose message has a NULL
//     argument gives no message, and the next check runs (the COALESCE of selector_guard).
//   * `LIMIT 1` without ORDER BY takes the first row. Here that is the first row of the
//     relation; the model's row order is the order the macro's CTE gives in practice.

#include "selector_validation.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>

namespace duckdb {

namespace {

//! A cell as the checks read it.
struct Cell {
	const SelectorCell *c;
	bool IsNull() const {
		return c->kind == SelectorCell::Kind::Null;
	}
	const std::string &Text() const {
		return c->text_value;
	}
	int64_t Int() const {
		return c->int_value;
	}
	bool Bool() const {
		return c->bool_value;
	}
};

//! One relation, read by column name.
class Rel {
public:
	Rel(const SelectorModel &model, const char *name) {
		for (const SelectorRelation &r : model.relations) {
			if (r.name == name) {
				rel_ = &r;
				return;
			}
		}
	}
	size_t Size() const {
		return rel_ ? rel_->rows.size() : 0;
	}
	bool Empty() const {
		return Size() == 0;
	}
	Cell Get(size_t row, const char *column) const {
		for (size_t i = 0; i < rel_->columns.size(); i++) {
			if (rel_->columns[i] == column) {
				return Cell {&rel_->rows[row][i]};
			}
		}
		static const SelectorCell null_cell;
		return Cell {&null_cell};
	}

private:
	const SelectorRelation *rel_ = nullptr;
};

bool In(const std::string &s, std::initializer_list<const char *> set) {
	for (const char *c : set) {
		if (s == c) {
			return true;
		}
	}
	return false;
}

bool IsCombinatorType(const std::string &t) {
	return In(t, {"child_selector", "descendant_selector", "sibling_selector", "adjacent_sibling_selector"});
}

//! ast_selector_doc_order_names(): :nth-seen, :Nth and :nth-in-doc.
bool IsDocOrderName(const std::string &n) {
	return In(n, {"nth-seen", "Nth", "nth-in-doc"});
}

//! The names of known_pseudo_class_names.
bool IsKnownPseudoClass(const std::string &n) {
	return IsDocOrderName(n) ||
	       In(n, {"first-child", "last-child", "nth-child", "empty", "root", "nth-of-type", "first-of-type",
	              "last-of-type", "named", "syntax", "definition", "reference", "declaration", "async", "static",
	              "abstract", "const", "public", "private", "protected", "decorated", "typed", "void", "variadic",
	              "calls", "called-by", "is-called", "is-referenced", "exported", "match", "contains", "is-scope",
	              "in-scope", "precedes", "follows"});
}

bool IsKnownAttribute(const std::string &n) {
	return In(n, {"name", "type", "language", "semantic", "modifier", "annotation", "qualified", "signature",
	              "params", "peek", "receiver", "file", "line"});
}

//! Substitute the `{}` of a format() string. Returns false if an argument is NULL (SQL: NULL result).
struct Message {
	bool null = false;
	std::string text;
};

Message Format(const std::string &pattern, const std::vector<const SelectorCell *> &args) {
	Message m;
	size_t next = 0;
	for (size_t i = 0; i < pattern.size(); i++) {
		if (pattern[i] == '{' && i + 1 < pattern.size() && pattern[i + 1] == '}') {
			if (next >= args.size() || args[next]->kind == SelectorCell::Kind::Null) {
				m.null = true;
				return m;
			}
			m.text += args[next++]->text_value;
			i++;
		} else {
			m.text.push_back(pattern[i]);
		}
	}
	return m;
}

//! The result of one check: no message (the CASE gave NULL), or a message.
struct CheckResult {
	bool has = false;
	std::string message;
};

CheckResult Say(const std::string &text) {
	return CheckResult {true, text};
}

CheckResult Say(const Message &m) {
	return m.null ? CheckResult() : CheckResult {true, m.text};
}

SelectorCell TextCell(const std::string &s) {
	return SelectorCell::Text(s);
}

// 1. parse_completeness_validation
CheckResult CheckParseCompleteness(const SelectorModel &model) {
	Rel unc(model, "sel_uncovered");
	if (unc.Empty()) {
		return CheckResult();
	}
	size_t first = 0; // ORDER BY node_id LIMIT 1
	for (size_t i = 1; i < unc.Size(); i++) {
		if (unc.Get(i, "node_id").Int() < unc.Get(first, "node_id").Int()) {
			first = i;
		}
	}
	return Say(Format("ast_select: malformed selector \xE2\x80\x94 the parse does not cover the "
	                  "whole selector text (unclosed bracket, stray token, or unknown "
	                  "construct) near \"{}\". Check brackets, quotes, and pseudo-class "
	                  "syntax.",
	                  {unc.Get(first, "peek").c}));
}

// 2. retired_scope_validation
CheckResult CheckRetiredScope(const SelectorModel &model) {
	Rel pcs(model, "pseudo_classes");
	for (size_t i = 0; i < pcs.Size(); i++) {
		if (pcs.Get(i, "pseudo_name").Text() == "scope") {
			return Say("ast_select: :scope is not a pseudo-class -- it was ambiguous between "
			           "three different operations. Use ::scope (pseudo-element) to MAP each "
			           "match to its enclosing scope; :is-scope or :is-scope(X) to FILTER to "
			           "nodes that ARE a scope (:is-scope(function), :is-scope(.fn#foo)); or "
			           ":in-scope(X) to FILTER by the scope a node is IN "
			           "(.fn:in-scope(.class#Animal)).");
		}
	}
	return CheckResult();
}

// 3. pseudo_class_validation
CheckResult CheckPseudoClass(const SelectorModel &model, const SelectorCheckEnv &env) {
	Rel pcs(model, "pseudo_classes");
	const std::string predicate_prefix = "ast_selector_predicate_";
	bool unregistered = false;
	for (size_t i = 0; i < pcs.Size() && !unregistered; i++) {
		const std::string &name = pcs.Get(i, "pseudo_name").Text();
		unregistered = !IsKnownPseudoClass(name) && !env.function_exists(predicate_prefix + name);
	}
	if (unregistered) {
		bool has_func_apply = env.function_exists("function_exists");
		// Without func_apply the name is the first unknown one; with it, the first unregistered one.
		for (size_t i = 0; i < pcs.Size(); i++) {
			const std::string &name = pcs.Get(i, "pseudo_name").Text();
			if (IsKnownPseudoClass(name)) {
				continue;
			}
			if (has_func_apply && env.function_exists(predicate_prefix + name)) {
				continue;
			}
			SelectorCell cell = TextCell(name);
			if (!has_func_apply) {
				return Say(Format("ast_select: unknown pseudo-class \":{}\". "
				                  "For dynamic custom predicates: "
				                  "INSTALL func_apply FROM community; then PRAGMA sitting_duck_enable_dynamic_predicates; "
				                  "Then define: CREATE MACRO ast_selector_predicate_{}(node, arg) AS (...). "
				                  "Or override ast_dispatch_predicate directly (see docs).",
				                  {&cell, &cell}));
			}
			return Say(Format("ast_select: unknown pseudo-class \":{}\". "
			                  "No macro named ast_selector_predicate_{} is registered.",
			                  {&cell, &cell}));
		}
	}
	size_t patterns = 0;
	for (size_t i = 0; i < pcs.Size(); i++) {
		patterns += In(pcs.Get(i, "pseudo_name").Text(), {"match", "contains"}) ? 1 : 0;
	}
	if (patterns > 1) {
		return Say("ast_select: only one :match or :contains pattern per selector. "
		           "To combine multiple patterns, chain ast_select calls via CTE.");
	}
	return CheckResult();
}

// 4. pseudo_element_validation
CheckResult CheckPseudoElement(const SelectorModel &model) {
	Rel pe(model, "pseudo_element");
	if (pe.Empty() || pe.Get(0, "element_name").IsNull()) {
		return CheckResult();
	}
	const std::string &name = pe.Get(0, "element_name").Text();
	if (In(name, {"parent", "parent-definition", "scope", "next-sibling", "prev-sibling", "previous-sibling",
	              "callers", "callees", "call-sites"})) {
		return CheckResult();
	}
	return Say(Format("ast_select: unknown pseudo-element \"::{}\". Supported: ::parent, "
	                  "::parent-definition, ::scope, ::next-sibling, ::prev-sibling, "
	                  "::callers, ::callees, ::call-sites.",
	                  {pe.Get(0, "element_name").c}));
}

// 5. attr_filter_validation
CheckResult CheckAttributeFilter(const SelectorModel &model) {
	Rel ac(model, "attr_conditions");
	for (size_t i = 0; i < ac.Size(); i++) {
		Cell name = ac.Get(i, "attr_name");
		if (!name.IsNull() && !IsKnownAttribute(name.Text())) {
			return Say(Format("ast_select: unknown attribute \"[{}...]\". Supported attributes: "
			                  "name, type, language, semantic, modifier, annotation, qualified, "
			                  "signature, params, peek, receiver, file, line.",
			                  {name.c}));
		}
	}
	for (size_t i = 0; i < ac.Size(); i++) {
		Cell name = ac.Get(i, "attr_name"), op = ac.Get(i, "attr_op");
		if (!name.IsNull() && !op.IsNull() && op.Text() != "=" &&
		    In(name.Text(), {"language", "semantic", "params", "line"})) {
			return Say(Format("ast_select: attribute \"{}\" only supports exact match (=), not \"{}\". "
			                  "For prefix/suffix/substring matching on node types use the type "
			                  "attribute operators \xE2\x80\x94 [type^=call], [type$=_statement], [type*=expr] "
			                  "(a bare type selector like `call` is now an EXACT match), or filter "
			                  "the result rows in SQL.",
			                  {name.c, op.c}));
		}
	}
	for (size_t i = 0; i < ac.Size(); i++) {
		Cell name = ac.Get(i, "attr_name"), op = ac.Get(i, "attr_op");
		if (!name.IsNull() && !op.IsNull() && name.Text() == "modifier" && In(op.Text(), {"^=", "$="})) {
			return Say("ast_select: attribute \"modifier\" supports = and *= (both meaning "
			           "\"has this modifier\" \xE2\x80\x94 modifiers is a list), not ^= or $=.");
		}
	}
	return CheckResult();
}

std::string Upper(std::string s) {
	for (char &c : s) {
		c = (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
	}
	return s;
}

std::string Lower(std::string s) {
	for (char &c : s) {
		c = (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
	}
	return s;
}

//! SQL LIKE: `%` any run, `_` any one character.
bool Like(const std::string &s, const std::string &pattern, size_t si = 0, size_t pi = 0) {
	for (; pi < pattern.size(); pi++) {
		if (pattern[pi] == '%') {
			for (size_t k = si; k <= s.size(); k++) {
				if (Like(s, pattern, k, pi + 1)) {
					return true;
				}
			}
			return false;
		}
		if (si >= s.size() || (pattern[pi] != '_' && pattern[pi] != s[si])) {
			return false;
		}
		si++;
	}
	return si == s.size();
}

// 6. semantic_class_validation
CheckResult CheckSemanticClass(const SelectorModel &model, const SelectorCheckEnv &env) {
	// all_semantic_classes: class names whose parent is a class_selector
	Rel names(model, "sel_class_names"), selectors(model, "sel_class_selectors");
	std::set<std::string> classes; // DISTINCT, ORDER BY cls (bytes)
	for (size_t i = 0; i < names.Size(); i++) {
		for (size_t j = 0; j < selectors.Size(); j++) {
			if (!names.Get(i, "parent_id").IsNull() &&
			    selectors.Get(j, "node_id").Int() == names.Get(i, "parent_id").Int() &&
			    !names.Get(i, "name").IsNull()) {
				classes.insert(names.Get(i, "name").Text());
			}
		}
	}
	for (const std::string &cls : classes) {
		std::string upper = Upper(cls);
		bool is_alias = std::find(env.semantic_aliases.begin(), env.semantic_aliases.end(), upper) !=
		                env.semantic_aliases.end();
		if (is_alias || env.is_semantic_type_name(upper)) {
			continue;
		}
		// unknown_semantic_class: the first unknown one, by name
		SelectorCell cls_cell = TextCell(cls);
		SelectorCell hint;
		if (IsKnownAttribute(Lower(cls))) {
			SelectorCell lower = TextCell(Lower(cls));
			Message m = Format("There is an ATTRIBUTE filter of that name -- did you mean "
			                   "[{}*=\"...\"]? A semantic class selects by node kind; an "
			                   "attribute filters by value.",
			                   {&lower});
			hint = TextCell(m.text);
		} else {
			// semantic_class_near_misses: DISTINCT selectors of aliases that start like the class, 6 at most
			std::string pattern = Upper(cls.substr(0, 3)) + "%";
			std::set<std::string> near;
			for (const std::string &alias : env.semantic_aliases) {
				if (Like(alias, pattern)) {
					near.insert("." + Lower(alias));
				}
			}
			std::string joined;
			size_t count = 0;
			for (const std::string &s : near) {
				if (count++ == 6) {
					break;
				}
				joined += (joined.empty() ? "" : ", ") + s;
			}
			if (!near.empty()) {
				SelectorCell h = TextCell(joined);
				hint = TextCell(Format("Did you mean: {}? Full list: "
				                       "SELECT selector, resolves_to FROM ast_semantic_aliases().",
				                       {&h})
				                    .text);
			} else {
				hint = TextCell("Full list: SELECT selector, resolves_to FROM ast_semantic_aliases().");
			}
		}
		return Say(Format("ast_select: unknown semantic class \".{}\". {}", {&cls_cell, &hint}));
	}
	return CheckResult();
}

//! The text of a node-id range check: s.node_id is inside an argument block.
bool InsideAnyArgBlock(const Rel &blocks, int64_t id) {
	for (size_t i = 0; i < blocks.Size(); i++) {
		int64_t b = blocks.Get(i, "node_id").Int();
		if (id > b && id <= b + blocks.Get(i, "descendant_count").Int()) {
			return true;
		}
	}
	return false;
}

// 7. combinator_validation
CheckResult CheckCombinator(const SelectorModel &model) {
	Rel left(model, "combinator_left"), right(model, "combinator_right");
	if (left.Empty()) {
		return CheckResult();
	}
	bool right_present = !right.Empty();
	if (IsCombinatorType(left.Get(0, "type").Text()) ||
	    (right_present && IsCombinatorType(right.Get(0, "type").Text()))) {
		return Say("ast_select: combinator chains of more than two steps (e.g. \"A B C\" or "
		           "\"A > B > C\") are not supported yet and would match nothing (issue #127). "
		           "Split the chain across ast_select calls, or express the inner step with :has().");
	}
	Rel attrs(model, "sel_attribute_selectors"), pcs(model, "sel_pseudo_classes"), blocks(model, "sel_arg_blocks");
	int64_t first = left.Get(0, "node_id").Int(), last = left.Get(0, "last_id").Int();
	bool filter_on_early_step = false;
	for (size_t i = 0; i < attrs.Size(); i++) {
		int64_t id = attrs.Get(i, "node_id").Int();
		filter_on_early_step = filter_on_early_step || (id >= first && id <= last && !InsideAnyArgBlock(blocks, id));
	}
	for (size_t i = 0; i < pcs.Size(); i++) {
		int64_t id = pcs.Get(i, "node_id").Int();
		filter_on_early_step = filter_on_early_step || (id >= first && id <= last && !InsideAnyArgBlock(blocks, id));
	}
	if (filter_on_early_step) {
		return Say("ast_select: attribute and pseudo-class filters are only supported on the last "
		           "step of a combinator (\"A B[name=x]\", \"A B:has(C)\"), not on an earlier step "
		           "(\"A[name=x] B\") (issue #127).");
	}
	Rel parts(model, "combinator_parts");
	auto unresolved = [&](const Rel &step, const char *type_col, const char *class_col, const char *id_col) {
		if (step.Empty() || parts.Empty() || step.Get(0, "type").IsNull()) {
			return false;
		}
		return step.Get(0, "type").Text() != "universal_selector" && parts.Get(0, type_col).IsNull() &&
		       parts.Get(0, class_col).IsNull() && parts.Get(0, id_col).IsNull();
	};
	if (unresolved(left, "left_type", "left_class", "left_id") ||
	    unresolved(right, "right_type", "right_class", "right_id")) {
		return Say("ast_select: could not resolve a type, .class or #id for a combinator step; "
		           "refusing to match every node (issue #127).");
	}
	return CheckResult();
}

// 8. selector_list_validation
CheckResult CheckSelectorList(const SelectorModel &model) {
	Rel lf(model, "list_filters");
	size_t pick = lf.Size();
	for (size_t i = 0; i < lf.Size(); i++) {
		if (lf.Get(i, "unsupported").Bool() &&
		    (pick == lf.Size() || lf.Get(i, "item_id").Int() < lf.Get(pick, "item_id").Int())) {
			pick = i;
		}
	}
	if (pick == lf.Size()) {
		return CheckResult();
	}
	return Say(Format("ast_select: a selector list (\"A, B\") may only hold type, .class and "
	                  "#id items, and \"{}\" is not one (issue #330). Run that item in its "
	                  "own ast_select call and combine the results with UNION.",
	                  {lf.Get(pick, "item_text").c}));
}

// 9. not_args_validation
CheckResult CheckNotArgs(const SelectorModel &model) {
	Rel f(model, "sel_arg_item_filters"), names(model, "sel_class_names"), outside(model, "sel_pcs_outside_any_args");
	size_t pick = f.Size();
	for (size_t i = 0; i < f.Size(); i++) {
		if (f.Get(i, "simple").Bool() || f.Get(i, "item_type").Text() == "pseudo_class_selector") {
			continue;
		}
		int64_t pcs_id = f.Get(i, "pcs_id").Int();
		bool is_not = false, is_outside = false;
		for (size_t j = 0; j < names.Size(); j++) {
			is_not = is_not || (!names.Get(j, "parent_id").IsNull() && names.Get(j, "parent_id").Int() == pcs_id &&
			                    names.Get(j, "name").Text() == "not");
		}
		for (size_t j = 0; j < outside.Size(); j++) {
			is_outside = is_outside || outside.Get(j, "pcs_id").Int() == pcs_id;
		}
		if (is_not && is_outside &&
		    (pick == f.Size() || f.Get(i, "item_id").Int() < f.Get(pick, "item_id").Int())) {
			pick = i;
		}
	}
	if (pick == f.Size()) {
		return CheckResult();
	}
	return Say(Format("ast_select: \"{}\" inside :not(...) is not supported (only a type, "
	                  "#name, .class, a pseudo-class or :has() are honored there; issue "
	                  "#330). Filter it in SQL over the result, or chain ast_select calls.",
	                  {f.Get(pick, "item_text").c}));
}

// 10. has_args_validation
CheckResult CheckHasArgs(const SelectorModel &model) {
	Rel blocks(model, "sel_has_arg_blocks"), attrs(model, "sel_attribute_selectors"),
	    pcs(model, "sel_pseudo_classes"), sel(model, "sel");
	auto any_inside = [&](const Rel &rel, bool combinators_only) {
		for (size_t i = 0; i < rel.Size(); i++) {
			if (combinators_only && !IsCombinatorType(rel.Get(i, "type").Text())) {
				continue;
			}
			int64_t id = rel.Get(i, "node_id").Int();
			for (size_t j = 0; j < blocks.Size(); j++) {
				int64_t b = blocks.Get(j, "args_id").Int();
				if (id > b && id <= b + blocks.Get(j, "args_descendants").Int()) {
					return true;
				}
			}
		}
		return false;
	};
	if (any_inside(attrs, false)) {
		return Say("ast_select: attribute filters inside :has(...) are not supported "
		           "(only a type, #name, and .class are honored there). Filter the "
		           "attribute in SQL over the result, or chain ast_select calls.");
	}
	if (any_inside(pcs, false)) {
		return Say("ast_select: pseudo-classes inside :has(...) are not supported "
		           "(only a type, #name, and .class are honored there). Chain "
		           "ast_select calls to compose conditions.");
	}
	if (any_inside(sel, true)) {
		return Say("ast_select: combinators inside :has(...) are not supported "
		           "(only a type, #name, and .class are honored there). Chain "
		           "ast_select calls to compose structural conditions.");
	}
	return CheckResult();
}

// 11. zero_arity_validation
CheckResult CheckZeroArity(const SelectorModel &model) {
	Rel pcs(model, "pseudo_classes");
	for (size_t i = 0; i < pcs.Size(); i++) {
		const std::string &name = pcs.Get(i, "pseudo_name").Text();
		if (!In(name, {"first-child", "last-child", "empty", "root", "first-of-type", "last-of-type", "named",
		               "syntax", "definition", "reference", "declaration", "async", "static", "abstract", "const",
		               "public", "private", "protected", "decorated", "typed", "void", "variadic", "is-called",
		               "is-referenced", "exported"})) {
			continue;
		}
		if (pcs.Get(i, "pseudo_arg").IsNull() && pcs.Get(i, "pseudo_arg_class").IsNull() &&
		    pcs.Get(i, "pseudo_arg_name").IsNull() && pcs.Get(i, "pseudo_arg_plain").IsNull()) {
			continue;
		}
		std::string hint;
		if (name == "typed") {
			hint = "It tests only WHETHER a type annotation is present. "
			       "To filter on the type itself use the attribute form, "
			       "e.g. [signature=\"None\"] or [signature*=\"int\"].";
		} else if (name == "decorated") {
			hint = "It tests only WHETHER a decorator is present. "
			       "To filter on which decorator, use the attribute "
			       "form, e.g. [annotation*=\"property\"].";
		} else {
			hint = "It is a boolean predicate -- write it with no parentheses.";
		}
		SelectorCell name_cell = TextCell(name), hint_cell = TextCell(hint);
		return Say(Format("ast_select: :{} takes no argument. {}", {&name_cell, &hint_cell}));
	}
	return CheckResult();
}

// 12. name_arg_validation
CheckResult CheckNameArg(const SelectorModel &model) {
	Rel pcs(model, "pseudo_classes");
	for (size_t i = 0; i < pcs.Size(); i++) {
		if (In(pcs.Get(i, "pseudo_name").Text(), {"calls", "called-by"}) && pcs.Get(i, "has_arg_block").Bool() &&
		    pcs.Get(i, "pseudo_arg").IsNull()) {
			return Say(Format("ast_select: :{}() takes a function NAME, for example :{}(execute). "
			                  "The argument given is not a name. It would be ignored, and the "
			                  "filter would then match every node with any call. Selector "
			                  "arguments (#name, .class, .class#name) are not supported here. "
			                  "To match regardless of name, write the pseudo-class bare, with "
			                  "no parentheses.",
			                  {pcs.Get(i, "pseudo_name").c, pcs.Get(i, "pseudo_name").c}));
		}
	}
	return CheckResult();
}

// 13. scope_arg_validation
CheckResult CheckScopeArg(const SelectorModel &model, const SelectorCheckEnv &env) {
	Rel pcs(model, "pseudo_classes");
	auto is_scope = [&](size_t i) {
		return In(pcs.Get(i, "pseudo_name").Text(), {"is-scope", "in-scope"});
	};
	// (a) a malformed #name on the keyword / type form
	size_t first_hash = pcs.Size();
	bool malformed = false;
	for (size_t i = 0; i < pcs.Size(); i++) {
		Cell plain = pcs.Get(i, "pseudo_arg_plain");
		if (!is_scope(i) || plain.IsNull() || plain.Text().find('#') == std::string::npos) {
			continue;
		}
		first_hash = std::min(first_hash, i);
		const std::string &p = plain.Text();
		size_t hashes = size_t(std::count(p.begin(), p.end(), '#'));
		size_t first = p.find('#');
		bool empty_before = first == 0; // split_part(p, '#', 1) = ''
		bool empty_after = hashes == 1 ? first + 1 == p.size() : p.find('#', first + 1) == first + 1;
		malformed = malformed || hashes > 1 || empty_before || empty_after;
	}
	if (malformed) {
		const SelectorCell *name = pcs.Get(first_hash, "pseudo_name").c;
		return Say(Format("ast_select: :{}({}) \xE2\x80\x94 malformed #name filter. Write one name after a "
		                  "single #, e.g. :{}(function#foo), :{}(.fn#foo) or "
		                  ":{}(function_definition#foo).",
		                  {name, pcs.Get(first_hash, "pseudo_arg_plain").c, name, name, name}));
	}
	// (b) a bare :in-scope
	for (size_t i = 0; i < pcs.Size(); i++) {
		if (pcs.Get(i, "pseudo_name").Text() == "in-scope" && pcs.Get(i, "pseudo_arg").IsNull() &&
		    pcs.Get(i, "pseudo_arg_class").IsNull() && pcs.Get(i, "pseudo_arg_plain").IsNull()) {
			return Say("ast_select: :in-scope requires an argument \xE2\x80\x94 a scope kind "
			           "(:in-scope(function)), a named scope (:in-scope(.fn#foo)), or a "
			           "node type (:in-scope(function_definition)). Use bare :is-scope to "
			           "select scope boundaries themselves.");
		}
	}
	// (c) a .class argument that is not function, class or module
	for (size_t i = 0; i < pcs.Size(); i++) {
		Cell cls = pcs.Get(i, "pseudo_arg_class");
		if (is_scope(i) && !cls.IsNull() && !env.is_scope_class(Upper(cls.Text()))) {
			return Say(Format("ast_select: :{}(.{}) is not supported. The semantic-class form of "
			                  ":scope / :in-scope currently accepts only function, class, or module "
			                  "(e.g. :scope(.fn), :in-scope(.class#Foo), :scope(.mod)). Arbitrary "
			                  "semantic scopes and full selectors are deferred to issue #145.",
			                  {pcs.Get(i, "pseudo_name").c, cls.c}));
		}
	}
	return CheckResult();
}

//! Does CAST(<digits> AS INTEGER) fail? `text` is [+-]?[0-9]+.
bool IntegerOverflows(const std::string &text) {
	size_t i = (text[0] == '+' || text[0] == '-') ? 1 : 0;
	bool negative = text[0] == '-';
	while (i + 1 < text.size() && text[i] == '0') {
		i++;
	}
	std::string digits = text.substr(i);
	if (digits.size() > 10) {
		return true;
	}
	long long v = std::strtoll(digits.c_str(), nullptr, 10);
	return negative ? v > 2147483648LL : v > 2147483647LL;
}

//! Does the :nth-*() argument make the macro's CAST(... AS INTEGER) fail? Only nth_a and a
//! plain integer are CAST; the offset of An+B uses TRY_CAST.
bool NthArgumentOverflows(const std::string &raw) {
	std::string s;
	for (char c : raw) {
		if (c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r') {
			continue;
		}
		s.push_back((c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c);
	}
	size_t sign = (!s.empty() && (s[0] == '+' || s[0] == '-')) ? 1 : 0;
	auto digits = [&](size_t from, size_t to) {
		if (from >= to) {
			return false;
		}
		for (size_t i = from; i < to; i++) {
			if (s[i] < '0' || s[i] > '9') {
				return false;
			}
		}
		return true;
	};
	if (digits(sign, s.size())) {
		return IntegerOverflows(s);
	}
	size_t n = s.find('n', sign);
	if (n == std::string::npos || !(n == sign || digits(sign, n))) {
		return false;
	}
	bool offset_ok = n + 1 == s.size() ||
	                 ((s[n + 1] == '+' || s[n + 1] == '-') && digits(n + 2, s.size()));
	return offset_ok && n > sign && IntegerOverflows(s.substr(0, n));
}

// 14. nth_child_validation
CheckResult CheckNthChild(const SelectorModel &model, SelectorCheckFailure &failure) {
	Rel pcs(model, "pseudo_classes");
	auto is_nth = [&](size_t i) {
		const std::string &n = pcs.Get(i, "pseudo_name").Text();
		return In(n, {"nth-child", "nth-of-type"}) || IsDocOrderName(n);
	};
	// The macro CASTs an overflowing An+B coefficient or integer when it reads nth_a / nth_b.
	for (size_t i = 0; i < pcs.Size(); i++) {
		Cell arg = pcs.Get(i, "nth_arg");
		if (is_nth(i) && !arg.IsNull() && NthArgumentOverflows(arg.Text())) {
			std::string norm;
			for (char c : arg.Text()) {
				if (!(c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r')) {
					norm.push_back((c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c);
				}
			}
			// The integer form is CAST from nth_norm itself; the An+B form from the regexp_extract of A.
			size_t n = norm.find('n');
			failure.failed = true;
			failure.conversion = true;
			failure.message = n == std::string::npos
			                      ? "Could not convert string '" + norm +
			                            "' to INT32 when casting from source column nth_norm"
			                      : "Could not convert string '" + norm.substr(0, n) + "' to INT32";
			return CheckResult {true, failure.message};
		}
	}
	size_t pick = pcs.Size();
	for (size_t i = 0; i < pcs.Size(); i++) {
		if (!is_nth(i) || !pcs.Get(i, "nth_a").IsNull()) {
			continue;
		}
		auto key = [&](size_t k) {
			return std::make_pair(pcs.Get(k, "pseudo_name").Text(),
			                      pcs.Get(k, "nth_arg").IsNull() ? std::string("...") : pcs.Get(k, "nth_arg").Text());
		};
		if (pick == pcs.Size() || key(i) < key(pick)) {
			pick = i;
		}
	}
	if (pick != pcs.Size()) {
		SelectorCell arg = pcs.Get(pick, "nth_arg").IsNull() ? TextCell("...") : *pcs.Get(pick, "nth_arg").c;
		return Say(Format("ast_select: :{}({}) is not supported. Write an integer, odd, "
		                  "even, or An+B such as 2n+1 (issue #337). The \"of S\" form is not "
		                  "supported.",
		                  {pcs.Get(pick, "pseudo_name").c, &arg}));
	}
	// #359: :Nth(N) counts from 1: min(pseudo_name || '(' || nth_arg) over the offenders
	bool found = false;
	std::string smallest;
	for (size_t i = 0; i < pcs.Size(); i++) {
		if (IsDocOrderName(pcs.Get(i, "pseudo_name").Text()) && !pcs.Get(i, "nth_a").IsNull() &&
		    pcs.Get(i, "nth_a").Int() == 0 && !pcs.Get(i, "nth_b").IsNull() && pcs.Get(i, "nth_b").Int() <= 0) {
			if (pcs.Get(i, "nth_arg").IsNull()) {
				continue; // NULL || is NULL, and min() skips it
			}
			std::string v = pcs.Get(i, "pseudo_name").Text() + "(" + pcs.Get(i, "nth_arg").Text();
			if (!found || v < smallest) {
				smallest = v;
				found = true;
			}
		}
	}
	if (found) {
		SelectorCell cell = TextCell(smallest);
		return Say(Format("ast_select: :{}) counts from 1. Write a position of 1 or more.", {&cell}));
	}
	return CheckResult();
}

} // namespace

SelectorCheckFailure CheckSelectorModel(const SelectorModel &model, const SelectorCheckEnv &env) {
	SelectorCheckFailure failure;
	// The order is the contract: the COALESCE of selector_guard in css_selectors.sql.
	auto first_message = [&](CheckResult r) {
		if (r.has && !failure.failed) {
			failure.failed = true;
			failure.message = r.message;
		}
		return failure.failed;
	};
	if (first_message(CheckParseCompleteness(model)) || first_message(CheckRetiredScope(model)) ||
	    first_message(CheckPseudoClass(model, env)) || first_message(CheckPseudoElement(model)) ||
	    first_message(CheckAttributeFilter(model)) || first_message(CheckSemanticClass(model, env)) ||
	    first_message(CheckCombinator(model)) || first_message(CheckSelectorList(model)) ||
	    first_message(CheckNotArgs(model)) || first_message(CheckHasArgs(model)) ||
	    first_message(CheckZeroArity(model)) || first_message(CheckNameArg(model)) ||
	    first_message(CheckScopeArg(model, env)) || first_message(CheckNthChild(model, failure))) {
		return failure;
	}
	return failure;
}

} // namespace duckdb
