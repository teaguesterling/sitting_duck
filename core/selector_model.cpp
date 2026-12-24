// Builds the SelectorModel from the css parse of one selector.
//
// Each block below re-derives one relation of the ast_select_from macro
// (core/sql_macros/css_selectors.sql). The relation names are the CTE names, and
// the comment on each block names the CTE it follows. ast_selector_model (the
// macro's own CTE text) is the reference: test/sql/ast_selector_model_parity.test
// compares the two, relation by relation.
//
// No DuckDB headers, and no SQL text: see selector_model.hpp.

#include "selector_model.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <utility>

namespace duckdb {

namespace {

typedef SelectorNode Node;
typedef SelectorCell Cell;
typedef SelectorRow Row;
typedef std::vector<const Node *> NodeList;

//! A nullable string: a SQL value that may be NULL.
struct OptText {
	bool set = false;
	std::string value;
	OptText() {
	}
	explicit OptText(const std::string &v) : set(true), value(v) {
	}
};

Cell ToCell(const OptText &t) {
	return t.set ? Cell::Text(t.value) : Cell::Null();
}

Cell ParentCell(const Node &n) {
	return n.has_parent ? Cell::Int(n.parent_id) : Cell::Null();
}

bool Within(int64_t id, const Node &outer) {
	return id > outer.node_id && id <= outer.node_id + outer.descendant_count;
}

bool InAnyBlock(int64_t id, const NodeList &blocks) {
	for (const Node *b : blocks) {
		if (Within(id, *b)) {
			return true;
		}
	}
	return false;
}

bool IsOneOf(const std::string &s, std::initializer_list<const char *> set) {
	for (const char *c : set) {
		if (s == c) {
			return true;
		}
	}
	return false;
}

bool IsCombinatorType(const std::string &t) {
	return IsOneOf(t, {"child_selector", "descendant_selector", "sibling_selector", "adjacent_sibling_selector"});
}

//! The pseudo-classes that count matches in document order (ast_selector_doc_order_names()).
bool IsDocOrderName(const std::string &n) {
	return IsOneOf(n, {"nth-seen", "Nth", "nth-in-doc"});
}

bool IsNthName(const std::string &n) {
	return n == "nth-child" || n == "nth-of-type" || IsDocOrderName(n);
}

//! The node types a plain type / .class / #id compound is made of.
bool IsSimpleItemType(const std::string &t) {
	return IsOneOf(t, {"tag_name", "identifier", "class_selector", "class_name", "id_selector", "id_name", ".", "#"});
}

//! trim(s, '"''') : strip quote characters from both ends.
std::string TrimQuotes(const std::string &s) {
	size_t b = 0, e = s.size();
	while (b < e && (s[b] == '"' || s[b] == '\'')) {
		b++;
	}
	while (e > b && (s[e - 1] == '"' || s[e - 1] == '\'')) {
		e--;
	}
	return s.substr(b, e - b);
}

//! regexp_extract(name, '.*:' || pseudo || '\(([^()]*)\)$', 1); '' when there is no match.
std::string NthArgument(const std::string &text, const std::string &pseudo) {
	if (text.empty() || text.back() != ')') {
		return "";
	}
	size_t close = text.size() - 1;
	size_t open = text.rfind('(', close);
	if (open == std::string::npos) {
		return "";
	}
	std::string arg = text.substr(open + 1, close - open - 1);
	if (arg.find(')') != std::string::npos) {
		return "";
	}
	std::string tail = ":" + pseudo;
	if (open < tail.size() || text.compare(open - tail.size(), tail.size(), tail) != 0) {
		return "";
	}
	return arg;
}

bool IsDigits(const std::string &s, size_t from, size_t to) {
	if (from >= to) {
		return false;
	}
	for (size_t i = from; i < to; i++) {
		if (s[i] < '0' || s[i] > '9') {
			return false;
		}
	}
	return true;
}

//! :nth-child(An+B), as (a, b). a is NULL when the argument is not An+B.
struct NthParts {
	bool valid = false;
	int64_t a = 0;
	int64_t b = 0;
};

NthParts ParseNth(const std::string &raw) {
	// lower(regexp_replace(nth_arg, '\s', '', 'g'))
	std::string s;
	for (char c : raw) {
		if (c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r') {
			continue;
		}
		s.push_back((c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c);
	}
	NthParts r;
	if (s == "odd" || s == "even") {
		r.valid = true;
		r.a = 2;
		r.b = s == "odd" ? 1 : 0;
		return r;
	}
	size_t sign = (!s.empty() && (s[0] == '+' || s[0] == '-')) ? 1 : 0;
	if (IsDigits(s, sign, s.size())) { // [+-]?[0-9]+
		r.valid = true;
		r.a = 0;
		r.b = std::strtoll(s.c_str(), nullptr, 10);
		return r;
	}
	size_t n = s.find('n', sign); // [+-]?[0-9]*n([+-][0-9]+)?
	if (n == std::string::npos) {
		return r;
	}
	bool coefficient_ok = n == sign || IsDigits(s, sign, n);
	bool offset_ok = n + 1 == s.size() ||
	                 ((s[n + 1] == '+' || s[n + 1] == '-') && IsDigits(s, n + 2, s.size()));
	if (!coefficient_ok || !offset_ok) {
		return r;
	}
	r.valid = true;
	std::string head = s.substr(0, n); // ^([+-]?[0-9]*)n
	r.a = (head.empty() || head == "+") ? 1 : (head == "-" ? -1 : std::strtoll(head.c_str(), nullptr, 10));
	// The macro reads the offset with TRY_CAST(... AS INTEGER) and COALESCEs a failure to 0 (#160 2a, F4).
	r.b = 0;
	if (n + 1 != s.size()) {
		errno = 0;
		long long offset = std::strtoll(s.c_str() + n + 1, nullptr, 10);
		if (errno != ERANGE && offset >= INT32_MIN && offset <= INT32_MAX) {
			r.b = offset;
		}
	}
	return r;
}

//! One row of pseudo_classes_raw.
struct RawPseudoClass {
	std::string name;
	OptText arg, arg_class, arg_name, arg_plain;
	bool has_arg_block = false;
	OptText nth_arg;
	bool negated = false;
};

//! ORDER BY of the pc_id window: every column, NULLs last, strings by bytes.
int CompareOpt(const OptText &a, const OptText &b) {
	if (a.set != b.set) {
		return a.set ? -1 : 1;
	}
	return a.set ? a.value.compare(b.value) : 0;
}

bool PseudoClassLess(const RawPseudoClass &a, const RawPseudoClass &b) {
	int c = a.name.compare(b.name);
	if (c == 0) c = CompareOpt(a.arg, b.arg);
	if (c == 0) c = CompareOpt(a.arg_class, b.arg_class);
	if (c == 0) c = CompareOpt(a.arg_name, b.arg_name);
	if (c == 0) c = CompareOpt(a.arg_plain, b.arg_plain);
	if (c == 0) c = int(a.has_arg_block) - int(b.has_arg_block);
	if (c == 0) c = int(a.negated) - int(b.negated);
	if (c == 0) c = CompareOpt(a.nth_arg, b.nth_arg);
	return c < 0;
}

//! The first row of a window `row_number() ... = 1` is the one that sorts first.
template <class T, class Less>
const T *FirstBy(const std::vector<T> &items, Less less) {
	const T *best = nullptr;
	for (const T &item : items) {
		if (!best || less(item, *best)) {
			best = &item;
		}
	}
	return best;
}

//! A selector node with an optional value, the unit of the "first X in the args of pcs Y" relations.
struct FirstPick {
	int64_t key = 0;
	std::string name;
};

class ModelBuilder {
public:
	explicit ModelBuilder(const std::vector<SelectorNode> &nodes) : nodes_(nodes) {
	}

	SelectorModel Build() {
		BuildTypedViews();
		BuildRoot();
		BuildCombinators();
		BuildSimpleFilters();
		BuildPseudoClassHelpers();
		BuildAttributeHelpers();
		BuildHasNotConditions();
		BuildAttrConditions();
		BuildPseudoClasses();
		BuildTail();
		return std::move(model_);
	}

private:
	const std::vector<SelectorNode> &nodes_;
	SelectorModel model_;

	// Typed views (the macro's sel_* CTEs), kept for the derivations below.
	NodeList tags_, class_names_, id_names_, class_selectors_, pcs_, pseudo_elements_, arg_blocks_;
	NodeList attr_selectors_, attr_names_, ints_, strings_, plains_;
	NodeList op_starswith_, op_caret_, op_dollar_;

	// The root, once resolved (zero or one row in the macro).
	const Node *root_raw_ = nullptr;
	const Node *root_ = nullptr;
	std::string root_type_; // sel_root.type, with `identifier` read as `tag_name`

	struct Pcs2Args {
		int64_t pcs_id, args_id, args_descendants;
	};
	std::vector<Pcs2Args> pcs_to_args_;

	struct ItemFilter {
		int64_t pcs_id, item_id;
		std::string item_type, item_text;
		OptText type_filter, name_filter, class_filter;
		bool simple;
	};
	std::vector<ItemFilter> item_filters_;

	// pcs_id -> first value, for sel_pcs_first_*.
	std::map<int64_t, OptText> first_tag_or_int_, first_string_, first_class_, first_id_, first_plain_;
	// attr_id -> first value, for sel_attr_first_*.
	std::map<int64_t, OptText> attr_name_, attr_plain_, attr_int_, attr_str_;

	std::vector<int64_t> outside_not_args_, outside_any_args_, attr_outside_args_;
	std::vector<RawPseudoClass> raw_pcs_;

	SelectorRelation &Add(const char *name, std::initializer_list<const char *> columns) {
		model_.relations.push_back(SelectorRelation());
		SelectorRelation &r = model_.relations.back();
		r.name = name;
		for (const char *c : columns) {
			r.columns.push_back(c);
		}
		return r;
	}

	NodeList OfType(const char *type) const {
		NodeList out;
		for (const Node &n : nodes_) {
			if (n.type == type) {
				out.push_back(&n);
			}
		}
		return out;
	}

	const Node *ById(int64_t id) const {
		// node_id is the index in document order; fall back to a scan if it is not.
		if (id >= 0 && size_t(id) < nodes_.size() && nodes_[size_t(id)].node_id == id) {
			return &nodes_[size_t(id)];
		}
		for (const Node &n : nodes_) {
			if (n.node_id == id) {
				return &n;
			}
		}
		return nullptr;
	}

	//! The 6-column typed view: sel_tag_names, sel_class_names, sel_id_names, ...
	void AddNamedView(const char *name, const NodeList &list) {
		SelectorRelation &r = Add(name, {"node_id", "parent_id", "name", "depth", "descendant_count", "sibling_index"});
		for (const Node *n : list) {
			r.rows.push_back({Cell::Int(n->node_id), ParentCell(*n), Cell::Text(n->name), Cell::Int(n->depth),
			                  Cell::Int(n->descendant_count), Cell::Int(n->sibling_index)});
		}
	}

	//! The 3-column typed view: sel_attribute_names, sel_integer_values, ...
	void AddValueView(const char *name, const NodeList &list) {
		SelectorRelation &r = Add(name, {"node_id", "parent_id", "name"});
		for (const Node *n : list) {
			r.rows.push_back({Cell::Int(n->node_id), ParentCell(*n), Cell::Text(n->name)});
		}
	}

	void AddOperatorView(const char *name, const NodeList &list) {
		SelectorRelation &r = Add(name, {"node_id", "parent_id"});
		for (const Node *n : list) {
			r.rows.push_back({Cell::Int(n->node_id), ParentCell(*n)});
		}
	}

	void BuildTypedViews() {
		SelectorRelation &sel = Add("sel", {"node_id", "type", "name", "parent_id", "depth", "sibling_index",
		                                    "descendant_count", "peek"});
		for (const Node &n : nodes_) {
			sel.rows.push_back({Cell::Int(n.node_id), Cell::Text(n.type), Cell::Text(n.name), ParentCell(n),
			                    Cell::Int(n.depth), Cell::Int(n.sibling_index), Cell::Int(n.descendant_count),
			                    n.has_peek ? Cell::Text(n.peek) : Cell::Null()});
		}
		tags_ = OfType("tag_name");
		class_names_ = OfType("class_name");
		id_names_ = OfType("id_name");
		class_selectors_ = OfType("class_selector");
		pcs_ = OfType("pseudo_class_selector");
		pseudo_elements_ = OfType("pseudo_element_selector");
		arg_blocks_ = OfType("arguments");
		attr_selectors_ = OfType("attribute_selector");
		attr_names_ = OfType("attribute_name");
		ints_ = OfType("integer_value");
		strings_ = OfType("string_value");
		plains_ = OfType("plain_value");
		op_starswith_ = OfType("*=");
		op_caret_ = OfType("^=");
		op_dollar_ = OfType("$=");

		AddNamedView("sel_tag_names", tags_);
		AddNamedView("sel_class_names", class_names_);
		AddNamedView("sel_id_names", id_names_);
		AddNamedView("sel_class_selectors", class_selectors_);
		AddNamedView("sel_pseudo_classes", pcs_);
		AddNamedView("sel_pseudo_elements", pseudo_elements_);

		SelectorRelation &args = Add("sel_arg_blocks", {"node_id", "parent_id", "descendant_count"});
		for (const Node *n : arg_blocks_) {
			args.rows.push_back({Cell::Int(n->node_id), ParentCell(*n), Cell::Int(n->descendant_count)});
		}
		SelectorRelation &attrs =
		    Add("sel_attribute_selectors", {"node_id", "parent_id", "descendant_count", "sibling_index"});
		for (const Node *n : attr_selectors_) {
			attrs.rows.push_back(
			    {Cell::Int(n->node_id), ParentCell(*n), Cell::Int(n->descendant_count), Cell::Int(n->sibling_index)});
		}
		AddValueView("sel_attribute_names", attr_names_);
		AddValueView("sel_integer_values", ints_);
		AddValueView("sel_string_values", strings_);
		AddValueView("sel_plain_values", plains_);

		SelectorRelation &steps = Add("sel_step_candidates", {"node_id", "parent_id", "type", "descendant_count",
		                                                     "sibling_index"});
		for (const Node &n : nodes_) {
			if (IsOneOf(n.type, {"tag_name", "class_selector", "id_selector", "attribute_selector",
			                     "pseudo_class_selector", "universal_selector", "child_selector",
			                     "descendant_selector", "sibling_selector", "adjacent_sibling_selector"})) {
				steps.rows.push_back({Cell::Int(n.node_id), ParentCell(n), Cell::Text(n.type),
				                      Cell::Int(n.descendant_count), Cell::Int(n.sibling_index)});
			}
		}
		AddOperatorView("sel_attr_op_starswith", op_starswith_);
		AddOperatorView("sel_attr_op_caret", op_caret_);
		AddOperatorView("sel_attr_op_dollar", op_dollar_);
	}

	// sel_root_raw, sel_pseudo_element_unwrap, sel_pseudo_class_unwrap, sel_root_resolved, sel_root, root_type
	void BuildRoot() {
		bool found = false;
		int64_t min_depth = 0;
		for (const Node &n : nodes_) {
			if (n.type != "stylesheet" && n.type != "ERROR" && (!found || n.depth < min_depth)) {
				found = true;
				min_depth = n.depth;
			}
		}
		if (found) {
			for (const Node &n : nodes_) { // LIMIT 1: the first node at the minimum depth
				if (n.type != "stylesheet" && n.type != "ERROR" && n.depth == min_depth) {
					root_raw_ = &n;
					break;
				}
			}
		}
		SelectorRelation &raw = Add("sel_root_raw", {"node_id", "type", "name", "descendant_count"});
		if (root_raw_) {
			raw.rows.push_back({Cell::Int(root_raw_->node_id), Cell::Text(root_raw_->type),
			                    Cell::Text(root_raw_->name), Cell::Int(root_raw_->descendant_count)});
		}

		// sel_pseudo_element_unwrap: for a pseudo-element root, its children ranked.
		SelectorRelation &unwrap = Add("sel_pseudo_element_unwrap", {"pe_node_id", "node_id", "rn"});
		const Node *unwrapped = nullptr; // rn = 1
		if (root_raw_ && root_raw_->type == "pseudo_element_selector") {
			std::vector<std::pair<std::pair<int, int64_t>, const Node *>> ranked;
			for (const Node &c : nodes_) {
				if (c.has_parent && c.parent_id == root_raw_->node_id && c.type != "::" &&
				    c.type != "pseudo_element_selector") {
					int key = (c.type != "::" && c.type != "tag_name" && c.type != "pseudo_element_selector")
					              ? 0
					              : (c.type == "tag_name" ? 1 : 2);
					ranked.push_back(std::make_pair(std::make_pair(key, c.sibling_index), &c));
				}
			}
			std::stable_sort(ranked.begin(), ranked.end(),
			                 [](const std::pair<std::pair<int, int64_t>, const Node *> &a,
			                    const std::pair<std::pair<int, int64_t>, const Node *> &b) { return a.first < b.first; });
			for (size_t i = 0; i < ranked.size(); i++) {
				unwrap.rows.push_back(
				    {Cell::Int(root_raw_->node_id), Cell::Int(ranked[i].second->node_id), Cell::Int(int64_t(i + 1))});
			}
			if (!ranked.empty()) {
				unwrapped = ranked[0].second;
			}
		}

		// sel_pseudo_class_unwrap: the shallowest combinator under a wrapped root, outside any arguments.
		SelectorRelation &pcu = Add("sel_pseudo_class_unwrap", {"node_id"});
		const Node *unwrapped_combinator = nullptr;
		if (root_raw_ && IsOneOf(root_raw_->type, {"pseudo_class_selector", "id_selector", "attribute_selector",
		                                           "class_selector"})) {
			for (const Node &c : nodes_) {
				if (IsCombinatorType(c.type) && !InAnyBlock(c.node_id, arg_blocks_) && Within(c.node_id, *root_raw_)) {
					if (!unwrapped_combinator || c.depth < unwrapped_combinator->depth ||
					    (c.depth == unwrapped_combinator->depth && c.node_id < unwrapped_combinator->node_id)) {
						unwrapped_combinator = &c;
					}
				}
			}
		}
		if (unwrapped_combinator) {
			pcu.rows.push_back({Cell::Int(unwrapped_combinator->node_id)});
		}

		// sel_root_resolved: COALESCE(pcu, unwrapped pseudo-element child, the raw root)
		SelectorRelation &resolved = Add("sel_root_resolved", {"raw_id", "chosen_id"});
		const Node *chosen = nullptr;
		if (root_raw_) {
			chosen = unwrapped_combinator ? unwrapped_combinator : (unwrapped ? unwrapped : root_raw_);
			resolved.rows.push_back({Cell::Int(root_raw_->node_id), Cell::Int(chosen->node_id)});
		}

		SelectorRelation &root = Add("sel_root", {"node_id", "type", "name", "descendant_count"});
		if (chosen) {
			root_ = chosen;
			root_type_ = chosen->type == "identifier" ? "tag_name" : chosen->type;
			root.rows.push_back({Cell::Int(chosen->node_id), Cell::Text(root_type_), Cell::Text(chosen->name),
			                     Cell::Int(chosen->descendant_count)});
		}
		SelectorRelation &rt = Add("root_type", {"type"});
		if (root_) {
			rt.rows.push_back({Cell::Text(root_type_)});
		}
	}

	// combinator_steps .. combinator_parts
	void BuildCombinators() {
		struct Step {
			const Node *node;
			int64_t first_rn, last_rn;
		};
		std::vector<Step> steps;
		if (root_ && IsCombinatorType(root_type_)) {
			NodeList candidates;
			for (const Node &c : nodes_) {
				if (c.has_parent && c.parent_id == root_->node_id &&
				    IsOneOf(c.type, {"tag_name", "class_selector", "id_selector", "attribute_selector",
				                     "pseudo_class_selector", "universal_selector", "child_selector",
				                     "descendant_selector", "sibling_selector", "adjacent_sibling_selector"})) {
					candidates.push_back(&c);
				}
			}
			for (const Node *c : candidates) {
				int64_t before = 0, after = 0; // rows with a smaller / larger sibling_index
				for (const Node *o : candidates) {
					before += o->sibling_index < c->sibling_index;
					after += o->sibling_index > c->sibling_index;
				}
				steps.push_back({c, before + 1, after + 1});
			}
		}
		SelectorRelation &st =
		    Add("combinator_steps", {"node_id", "type", "descendant_count", "first_rn", "last_rn"});
		const Node *left = nullptr, *right = nullptr;
		for (const Step &s : steps) {
			st.rows.push_back({Cell::Int(s.node->node_id), Cell::Text(s.node->type),
			                   Cell::Int(s.node->descendant_count), Cell::Int(s.first_rn), Cell::Int(s.last_rn)});
			if (s.first_rn == 1) left = s.node;
			if (s.last_rn == 1) right = s.node;
		}
		SelectorRelation &l = Add("combinator_left", {"node_id", "type", "last_id"});
		if (left) {
			l.rows.push_back({Cell::Int(left->node_id), Cell::Text(left->type),
			                  Cell::Int(left->node_id + left->descendant_count)});
		}
		SelectorRelation &r = Add("combinator_right", {"node_id", "type"});
		if (right) {
			r.rows.push_back({Cell::Int(right->node_id), Cell::Text(right->type)});
		}

		// The side of a node: inside the left step's id range, or not.
		struct Sided {
			bool is_left;
			const Node *node;
		};
		std::vector<Sided> tags, classes, ids;
		if (left) {
			int64_t last_id = left->node_id + left->descendant_count;
			for (const Node *t : tags_) {
				if (!InAnyBlock(t->node_id, arg_blocks_)) {
					tags.push_back({t->node_id >= left->node_id && t->node_id <= last_id, t});
				}
			}
			for (const Node *cn : class_names_) {
				const Node *cs = cn->has_parent ? ById(cn->parent_id) : nullptr;
				if (cs && cs->type == "class_selector" && !InAnyBlock(cs->node_id, arg_blocks_)) {
					classes.push_back({cs->node_id >= left->node_id && cs->node_id <= last_id, cn});
				}
			}
			for (const Node *i : id_names_) {
				if (!InAnyBlock(i->node_id, arg_blocks_)) {
					ids.push_back({i->node_id >= left->node_id && i->node_id <= last_id, i});
				}
			}
		}
		AddSided("combinator_tags", tags);
		AddSided("combinator_classes", classes);
		AddSided("combinator_ids", ids);

		SelectorRelation &parts = Add("combinator_parts", {"left_type", "right_type", "left_class", "right_class",
		                                                   "left_id", "right_id"});
		parts.rows.push_back({FirstOfSide(tags, true), FirstOfSide(tags, false), FirstOfSide(classes, true),
		                      FirstOfSide(classes, false), FirstOfSide(ids, true), FirstOfSide(ids, false)});
	}

	template <class T>
	void AddSided(const char *name, const std::vector<T> &items) {
		SelectorRelation &r = Add(name, {"side", "node_id", "name"});
		for (const T &s : items) {
			r.rows.push_back({Cell::Text(s.is_left ? "left" : "right"), Cell::Int(s.node->node_id),
			                  Cell::Text(s.node->name)});
		}
	}

	//! arg_min(name, node_id) over one side. Items are in node order.
	template <class T>
	Cell FirstOfSide(const std::vector<T> &items, bool is_left) const {
		const T *best = nullptr;
		for (const T &s : items) {
			if (s.is_left == is_left && (!best || s.node->node_id < best->node->node_id)) {
				best = &s;
			}
		}
		return best ? Cell::Text(best->node->name) : Cell::Null();
	}

	// simple_type_candidates .. simple_class
	void BuildSimpleFilters() {
		SelectorRelation &tc = Add("simple_type_candidates", {"name", "depth", "rn"});
		OptText type_filter;
		if (root_) {
			std::vector<const Node *> cands;
			for (const Node *t : tags_) {
				if (t->node_id >= root_->node_id && t->node_id <= root_->node_id + root_->descendant_count &&
				    !InAnyBlock(t->node_id, arg_blocks_)) {
					cands.push_back(t);
				}
			}
			std::stable_sort(cands.begin(), cands.end(), [](const Node *a, const Node *b) {
				return a->depth != b->depth ? a->depth < b->depth : a->node_id < b->node_id;
			});
			for (size_t i = 0; i < cands.size(); i++) {
				tc.rows.push_back({Cell::Text(cands[i]->name), Cell::Int(cands[i]->depth), Cell::Int(int64_t(i + 1))});
			}
			if (!cands.empty()) {
				type_filter = OptText(cands[0]->name);
			} else if (root_type_ == "tag_name") {
				type_filter = OptText(root_->name);
			}
		}
		Add("simple_type", {"type_filter"}).rows.push_back({ToCell(type_filter)});

		SelectorRelation &ic = Add("simple_id_candidates", {"name", "rn"});
		OptText id_filter;
		if (root_) {
			int64_t rn = 0;
			for (const Node *i : id_names_) { // node order
				if (Within(i->node_id, *root_) && !InAnyBlock(i->node_id, arg_blocks_)) {
					ic.rows.push_back({Cell::Text(i->name), Cell::Int(++rn)});
					if (rn == 1) id_filter = OptText(i->name);
				}
			}
		}
		Add("simple_id", {"name_filter"}).rows.push_back({ToCell(id_filter)});

		SelectorRelation &cc = Add("simple_class_candidates", {"name", "rn"});
		OptText class_filter;
		int64_t rn = 0;
		for (const Node *cn : class_names_) {
			const Node *cs = cn->has_parent ? ById(cn->parent_id) : nullptr;
			if (cs && cs->type == "class_selector" && !InAnyBlock(cs->node_id, arg_blocks_)) {
				cc.rows.push_back({Cell::Text(cn->name), Cell::Int(++rn)});
				if (rn == 1) class_filter = OptText(cn->name);
			}
		}
		Add("simple_class", {"class_filter"}).rows.push_back({ToCell(class_filter)});
	}

	//! Fold "first by node_id, per pseudo-class" into a map: the lowest key wins.
	void PickFirst(std::map<int64_t, std::pair<int64_t, std::string>> &best, int64_t pcs_id, int64_t key,
	               const std::string &name) {
		auto it = best.find(pcs_id);
		if (it == best.end() || key < it->second.first) {
			best[pcs_id] = std::make_pair(key, name);
		}
	}

	void EmitFirst(const char *name, const std::map<int64_t, std::pair<int64_t, std::string>> &best,
	               std::map<int64_t, OptText> &out, bool trim) {
		SelectorRelation &r = Add(name, {"pcs_id", "name"});
		for (const auto &kv : best) {
			std::string v = trim ? TrimQuotes(kv.second.second) : kv.second.second;
			r.rows.push_back({Cell::Int(kv.first), Cell::Text(v)});
			out[kv.first] = OptText(v);
		}
	}

	// sel_pcs_to_args .. sel_pcs_outside_any_args
	void BuildPseudoClassHelpers() {
		SelectorRelation &pa = Add("sel_pcs_to_args", {"pcs_id", "args_id", "args_descendants"});
		for (const Node *p : pcs_) {
			for (const Node *a : arg_blocks_) {
				if (a->has_parent && a->parent_id == p->node_id) {
					pcs_to_args_.push_back({p->node_id, a->node_id, a->descendant_count});
					pa.rows.push_back({Cell::Int(p->node_id), Cell::Int(a->node_id), Cell::Int(a->descendant_count)});
				}
			}
		}
		SelectorRelation &flat = Add("sel_nodes_flat", {"node_id", "parent_id", "type", "name", "descendant_count"});
		for (const Node &n : nodes_) {
			flat.rows.push_back({Cell::Int(n.node_id), ParentCell(n), Cell::Text(n.type), Cell::Text(n.name),
			                     Cell::Int(n.descendant_count)});
		}

		// sel_arg_item_filters
		SelectorRelation &f = Add("sel_arg_item_filters", {"pcs_id", "item_id", "item_type", "item_text", "type_filter",
		                                                   "name_filter", "class_filter", "simple"});
		for (const Pcs2Args &p : pcs_to_args_) {
			for (const Node &i : nodes_) {
				if (!(i.has_parent && i.parent_id == p.args_id) || IsOneOf(i.type, {"(", ")", ","})) {
					continue;
				}
				ItemFilter item;
				item.pcs_id = p.pcs_id;
				item.item_id = i.node_id;
				item.item_type = i.type;
				item.item_text = i.name;
				item.simple = true;
				for (const Node &n : nodes_) { // the item and its subtree, in node order
					if (n.node_id < i.node_id || n.node_id > i.node_id + i.descendant_count) {
						continue;
					}
					if (n.type == "tag_name" && !item.type_filter.set) item.type_filter = OptText(n.name);
					if (n.type == "id_name" && !item.name_filter.set) item.name_filter = OptText(n.name);
					if (n.type == "class_name" && !item.class_filter.set) item.class_filter = OptText(n.name);
					item.simple = item.simple && IsSimpleItemType(n.type);
				}
				f.rows.push_back({Cell::Int(item.pcs_id), Cell::Int(item.item_id), Cell::Text(item.item_type),
				                  Cell::Text(item.item_text), ToCell(item.type_filter), ToCell(item.name_filter),
				                  ToCell(item.class_filter), Cell::Bool(item.simple)});
				item_filters_.push_back(item);
			}
		}

		// sel_pcs_first_*: the first node of a kind inside the arguments, per pseudo-class
		typedef std::map<int64_t, std::pair<int64_t, std::string>> Firsts;
		Firsts id_name, class_name, tag_or_int, string_value, plain_value;
		for (const Pcs2Args &p : pcs_to_args_) {
			Node args_range;
			args_range.node_id = p.args_id;
			args_range.descendant_count = p.args_descendants;
			for (const Node *i : id_names_) {
				if (Within(i->node_id, args_range)) PickFirst(id_name, p.pcs_id, i->node_id, i->name);
			}
			for (const Node *cs : class_selectors_) {
				if (!Within(cs->node_id, args_range)) continue;
				for (const Node *cn : class_names_) {
					if (cn->has_parent && cn->parent_id == cs->node_id) {
						PickFirst(class_name, p.pcs_id, cs->node_id, cn->name);
					}
				}
			}
			for (const Node *t : tags_) {
				if (Within(t->node_id, args_range)) PickFirst(tag_or_int, p.pcs_id, t->node_id, t->name);
			}
			for (const Node *i : ints_) {
				if (Within(i->node_id, args_range)) PickFirst(tag_or_int, p.pcs_id, i->node_id, i->name);
			}
			for (const Node *s : strings_) {
				if (Within(s->node_id, args_range)) PickFirst(string_value, p.pcs_id, s->node_id, s->name);
			}
			for (const Node *v : plains_) {
				if (Within(v->node_id, args_range)) PickFirst(plain_value, p.pcs_id, v->node_id, v->name);
			}
		}
		EmitFirst("sel_pcs_first_id_name", id_name, first_id_, false);
		EmitFirst("sel_pcs_first_class_name", class_name, first_class_, false);
		EmitFirst("sel_pcs_first_tag_or_int", tag_or_int, first_tag_or_int_, false);
		EmitFirst("sel_pcs_first_string", string_value, first_string_, true);
		EmitFirst("sel_pcs_first_plain_value", plain_value, first_plain_, false);

		// sel_not_arg_blocks
		NodeList not_blocks;
		SelectorRelation &nb = Add("sel_not_arg_blocks", {"node_id", "descendant_count"});
		for (const Node *a : arg_blocks_) {
			for (const Node *np : pcs_) {
				if (!(a->has_parent && np->node_id == a->parent_id)) continue;
				for (const Node *ncn : class_names_) {
					if (ncn->has_parent && ncn->parent_id == np->node_id && ncn->name == "not") {
						nb.rows.push_back({Cell::Int(a->node_id), Cell::Int(a->descendant_count)});
						not_blocks.push_back(a);
					}
				}
			}
		}
		SelectorRelation &on = Add("sel_pcs_outside_not_args", {"pcs_id"});
		SelectorRelation &oa = Add("sel_pcs_outside_any_args", {"pcs_id"});
		for (const Node *p : pcs_) {
			if (!InAnyBlock(p->node_id, not_blocks)) {
				on.rows.push_back({Cell::Int(p->node_id)});
				outside_not_args_.push_back(p->node_id);
			}
			if (!InAnyBlock(p->node_id, arg_blocks_)) {
				oa.rows.push_back({Cell::Int(p->node_id)});
				outside_any_args_.push_back(p->node_id);
			}
		}
		SelectorRelation &ao = Add("sel_attr_outside_args", {"attr_id"});
		for (const Node *s : attr_selectors_) {
			if (!InAnyBlock(s->node_id, arg_blocks_)) {
				ao.rows.push_back({Cell::Int(s->node_id)});
				attr_outside_args_.push_back(s->node_id);
			}
		}
	}

	// sel_attr_first_name / _plain / _int / _str: the first value under each parent
	void BuildAttributeHelpers() {
		struct Spec {
			const char *name;
			const NodeList *list;
			std::map<int64_t, OptText> *out;
			bool trim;
		};
		Spec specs[] = {{"sel_attr_first_name", &attr_names_, &attr_name_, false},
		                {"sel_attr_first_plain", &plains_, &attr_plain_, false},
		                {"sel_attr_first_int", &ints_, &attr_int_, false},
		                {"sel_attr_first_str", &strings_, &attr_str_, true}};
		for (const Spec &s : specs) {
			SelectorRelation &r = Add(s.name, {"attr_id", "name"});
			std::map<int64_t, const Node *> first;
			for (const Node *n : *s.list) {
				if (!n->has_parent) continue; // a NULL-parent group has no attribute to join
				if (!first.count(n->parent_id)) first[n->parent_id] = n;
			}
			for (const auto &kv : first) {
				std::string v = s.trim ? TrimQuotes(kv.second->name) : kv.second->name;
				r.rows.push_back({Cell::Int(kv.first), Cell::Text(v)});
				(*s.out)[kv.first] = OptText(v);
			}
		}
		// A NULL-parent value (a root-level plain_value) is its own group in the macro.
		// It joins to no attribute_selector, so it never reaches attr_conditions; it is
		// still a row of the relation.
		for (size_t k = 0; k < 4; k++) {
			SelectorRelation *rel = nullptr;
			for (SelectorRelation &r : model_.relations) {
				if (r.name == specs[k].name) rel = &r;
			}
			const Node *first_null = nullptr;
			for (const Node *n : *specs[k].list) {
				if (!n->has_parent) {
					first_null = n;
					break;
				}
			}
			if (first_null && rel) {
				rel->rows.push_back({Cell::Null(), Cell::Text(specs[k].trim ? TrimQuotes(first_null->name)
				                                                             : first_null->name)});
			}
		}
	}

	bool Contains(const std::vector<int64_t> &v, int64_t x) const {
		return std::find(v.begin(), v.end(), x) != v.end();
	}

	bool HasChildNamed(int64_t parent, const char *name) const {
		for (const Node *cn : class_names_) {
			if (cn->has_parent && cn->parent_id == parent && cn->name == name) return true;
		}
		return false;
	}

	// has_conditions, sel_not_to_has, not_has_conditions, not_simple_conditions
	void BuildHasNotConditions() {
		SelectorRelation &has = Add("has_conditions", {"has_id", "has_type", "has_name", "has_class"});
		for (const Node *p : pcs_) {
			if (!HasChildNamed(p->node_id, "has") || !Contains(outside_not_args_, p->node_id)) continue;
			size_t joined = 0;
			for (const ItemFilter &f : item_filters_) {
				if (f.pcs_id != p->node_id) continue;
				joined++;
				has.rows.push_back({Cell::Int(p->node_id), ToCell(f.type_filter), ToCell(f.name_filter),
				                    ToCell(f.class_filter)});
			}
			if (!joined) {
				has.rows.push_back({Cell::Int(p->node_id), Cell::Null(), Cell::Null(), Cell::Null()});
			}
		}

		SelectorRelation &n2h = Add("sel_not_to_has", {"not_pcs_id", "has_pcs_id"});
		std::vector<std::pair<int64_t, int64_t>> pairs;
		for (const Node *np : pcs_) {
			if (!HasChildNamed(np->node_id, "not")) continue;
			for (const Node *na : arg_blocks_) {
				if (!(na->has_parent && na->parent_id == np->node_id)) continue;
				for (const Node *hp : pcs_) {
					if (Within(hp->node_id, *na) && HasChildNamed(hp->node_id, "has")) {
						n2h.rows.push_back({Cell::Int(np->node_id), Cell::Int(hp->node_id)});
						pairs.push_back(std::make_pair(np->node_id, hp->node_id));
					}
				}
			}
		}
		SelectorRelation &nh = Add("not_has_conditions", {"not_id", "not_has_type", "not_has_name", "not_has_class"});
		for (const auto &pr : pairs) {
			size_t joined = 0;
			for (const ItemFilter &f : item_filters_) {
				if (f.pcs_id != pr.second) continue;
				joined++;
				nh.rows.push_back({Cell::Int(pr.first), ToCell(f.type_filter), ToCell(f.name_filter),
				                   ToCell(f.class_filter)});
			}
			if (!joined) {
				nh.rows.push_back({Cell::Int(pr.first), Cell::Null(), Cell::Null(), Cell::Null()});
			}
		}

		SelectorRelation &ns = Add("not_simple_conditions", {"type_filter", "name_filter", "class_filter"});
		for (const ItemFilter &f : item_filters_) {
			if (f.simple && HasChildNamed(f.pcs_id, "not") && Contains(outside_any_args_, f.pcs_id)) {
				ns.rows.push_back({ToCell(f.type_filter), ToCell(f.name_filter), ToCell(f.class_filter)});
			}
		}
	}

	static bool HasParentIn(const NodeList &ops, int64_t attr_id) {
		for (const Node *o : ops) {
			if (o->has_parent && o->parent_id == attr_id) return true;
		}
		return false;
	}

	static OptText Lookup(const std::map<int64_t, OptText> &m, int64_t k) {
		auto it = m.find(k);
		return it == m.end() ? OptText() : it->second;
	}

	// attr_conditions
	void BuildAttrConditions() {
		SelectorRelation &r = Add("attr_conditions", {"attr_name", "attr_value", "attr_op", "attr_value_esc"});
		for (const Node *s : attr_selectors_) {
			if (!Contains(attr_outside_args_, s->node_id)) continue;
			OptText name = Lookup(attr_name_, s->node_id);
			OptText value = Lookup(attr_plain_, s->node_id);
			if (!value.set) value = Lookup(attr_str_, s->node_id);
			if (!value.set) value = Lookup(attr_int_, s->node_id);
			const char *op = HasParentIn(op_starswith_, s->node_id) ? "*="
			                 : HasParentIn(op_caret_, s->node_id)   ? "^="
			                 : HasParentIn(op_dollar_, s->node_id)  ? "$="
			                                                         : "=";
			OptText esc;
			if (value.set) { // replace '\' '%' '_' with their escaped forms
				std::string e;
				for (char c : value.value) {
					if (c == '\\' || c == '%' || c == '_') e.push_back('\\');
					e.push_back(c);
				}
				esc = OptText(e);
			}
			r.rows.push_back({ToCell(name), ToCell(value), Cell::Text(op), ToCell(esc)});
		}
	}

	// pseudo_classes_raw, pseudo_classes
	void BuildPseudoClasses() {
		for (const Node *pc : pcs_) {
			for (const Node *cn : class_names_) {
				if (!(cn->has_parent && cn->parent_id == pc->node_id)) continue;
				bool negated_branch = false;
				if (Contains(outside_any_args_, pc->node_id) && cn->name != "has" && cn->name != "not") {
					AddRaw(*pc, *cn, false);
				}
				// The negated branch: pc is a direct child of the arguments of a top-level :not().
				const Node *args = pc->has_parent ? ById(pc->parent_id) : nullptr;
				const Node *not_pcs = (args && args->type == "arguments" && args->has_parent) ? ById(args->parent_id) : nullptr;
				if (not_pcs && not_pcs->type == "pseudo_class_selector" && cn->name != "has") {
					for (const Node *ncn : class_names_) {
						if (ncn->has_parent && ncn->parent_id == not_pcs->node_id && ncn->name == "not" &&
						    Contains(outside_any_args_, not_pcs->node_id)) {
							negated_branch = true;
							AddRaw(*pc, *cn, true);
						}
					}
				}
				(void)negated_branch;
			}
		}
		SelectorRelation &raw =
		    Add("pseudo_classes_raw", {"pseudo_name", "pseudo_arg", "pseudo_arg_class", "pseudo_arg_name",
		                               "pseudo_arg_plain", "has_arg_block", "nth_arg", "negated"});
		for (const RawPseudoClass &p : raw_pcs_) {
			raw.rows.push_back({Cell::Text(p.name), ToCell(p.arg), ToCell(p.arg_class), ToCell(p.arg_name),
			                    ToCell(p.arg_plain), Cell::Bool(p.has_arg_block), ToCell(p.nth_arg),
			                    Cell::Bool(p.negated)});
		}

		// pc_id: row_number() over the raw columns, NULLs last
		std::vector<const RawPseudoClass *> order;
		for (const RawPseudoClass &p : raw_pcs_) order.push_back(&p);
		std::stable_sort(order.begin(), order.end(), [](const RawPseudoClass *a, const RawPseudoClass *b) {
			return PseudoClassLess(*a, *b);
		});
		SelectorRelation &pc = Add("pseudo_classes", {"pseudo_name", "pseudo_arg", "pseudo_arg_class", "pseudo_arg_name",
		                                              "pseudo_arg_plain", "has_arg_block", "negated", "nth_arg",
		                                              "nth_a", "nth_b", "pc_id"});
		for (size_t i = 0; i < order.size(); i++) {
			const RawPseudoClass &p = *order[i];
			OptText arg = p.arg, arg_name = p.arg_name;
			// #184: `function#foo` arrives as one plain_value; split it for is-scope / in-scope.
			if ((p.name == "is-scope" || p.name == "in-scope") && p.arg_plain.set &&
			    p.arg_plain.value.find('#') != std::string::npos) {
				const std::string &v = p.arg_plain.value;
				size_t first = v.find('#');
				size_t second = v.find('#', first + 1);
				arg = OptText(v.substr(0, first));
				arg_name = OptText(second == std::string::npos ? v.substr(first + 1)
				                                              : v.substr(first + 1, second - first - 1));
			}
			Cell a = Cell::Null(), b = Cell::Null();
			if (p.nth_arg.set) {
				NthParts n = ParseNth(p.nth_arg.value);
				if (n.valid) {
					a = Cell::Int(n.a);
					b = Cell::Int(n.b);
				}
			}
			pc.rows.push_back({Cell::Text(p.name), ToCell(arg), ToCell(p.arg_class), ToCell(arg_name),
			                   ToCell(p.arg_plain), Cell::Bool(p.has_arg_block), Cell::Bool(p.negated),
			                   ToCell(p.nth_arg), a, b, Cell::Int(int64_t(i + 1))});
		}
	}

	void AddRaw(const Node &pc, const Node &cn, bool negated) {
		// LEFT JOIN sel_pcs_to_args: one row per arguments block, or one row without
		std::vector<bool> block_flags;
		for (const Pcs2Args &p : pcs_to_args_) {
			if (p.pcs_id == pc.node_id) block_flags.push_back(true);
		}
		if (block_flags.empty()) block_flags.push_back(false);
		for (bool has_block : block_flags) {
			RawPseudoClass r;
			r.name = cn.name;
			r.arg = Lookup(first_tag_or_int_, pc.node_id);
			if (!r.arg.set) r.arg = Lookup(first_string_, pc.node_id);
			r.arg_class = Lookup(first_class_, pc.node_id);
			r.arg_name = Lookup(first_id_, pc.node_id);
			r.arg_plain = Lookup(first_plain_, pc.node_id);
			r.has_arg_block = has_block;
			if (IsNthName(cn.name)) r.nth_arg = OptText(NthArgument(pc.name, cn.name));
			r.negated = negated;
			raw_pcs_.push_back(r);
		}
	}

	// sel_pe_tag_names_ranked, pseudo_element, sel_has_arg_blocks, sel_uncovered, list_items, list_filters
	void BuildTail() {
		SelectorRelation &ranked = Add("sel_pe_tag_names_ranked", {"name", "rn"});
		std::vector<const Node *> pe_tags;
		for (const Node *t : tags_) {
			for (const Node *pe : pseudo_elements_) {
				if (t->has_parent && pe->node_id == t->parent_id) pe_tags.push_back(t);
			}
		}
		std::stable_sort(pe_tags.begin(), pe_tags.end(), [](const Node *a, const Node *b) {
			return a->sibling_index != b->sibling_index ? a->sibling_index > b->sibling_index : a->node_id < b->node_id;
		});
		for (size_t i = 0; i < pe_tags.size(); i++) {
			ranked.rows.push_back({Cell::Text(pe_tags[i]->name), Cell::Int(int64_t(i + 1))});
		}
		Add("pseudo_element", {"element_name"})
		    .rows.push_back({pe_tags.empty() ? Cell::Null() : Cell::Text(pe_tags[0]->name)});

		SelectorRelation &has_blocks = Add("sel_has_arg_blocks", {"args_id", "args_descendants"});
		for (const Pcs2Args &p : pcs_to_args_) {
			for (const Node *cn : class_names_) {
				if (cn->has_parent && cn->parent_id == p.pcs_id && cn->name == "has") {
					has_blocks.rows.push_back({Cell::Int(p.args_id), Cell::Int(p.args_descendants)});
				}
			}
		}

		// sel_uncovered: nodes the parse leaves outside the root, or error nodes inside it
		SelectorRelation &unc = Add("sel_uncovered", {"node_id", "peek"});
		if (root_raw_) {
			std::vector<int64_t> nth_arg_blocks;
			for (const Node *ab : arg_blocks_) {
				for (const Node *cn : class_names_) {
					if (ab->has_parent && cn->has_parent && cn->parent_id == ab->parent_id && IsNthName(cn->name)) {
						nth_arg_blocks.push_back(ab->node_id);
					}
				}
			}
			for (const Node &n : nodes_) {
				const Node &r = *root_raw_;
				bool in_root = n.node_id >= r.node_id && n.node_id <= r.node_id + r.descendant_count;
				bool ancestor = n.node_id < r.node_id && n.node_id + n.descendant_count >= r.node_id + r.descendant_count;
				bool stray = ((n.type == "ERROR" || n.type == "MISSING") && n.node_id > r.node_id) ||
				             (!in_root && !ancestor);
				if (!stray) continue;
				if (n.type == "ERROR" && Contains(nth_arg_blocks, n.has_parent ? n.parent_id : -1)) continue;
				bool in_pseudo_element = false;
				for (const Node *pe : pseudo_elements_) {
					if (n.node_id >= pe->node_id && n.node_id <= pe->node_id + pe->descendant_count) {
						in_pseudo_element = true;
					}
				}
				if (in_pseudo_element) continue;
				unc.rows.push_back({Cell::Int(n.node_id), n.has_peek ? Cell::Text(n.peek) : Cell::Null()});
			}
		}

		// list_items, list_filters: the items of "A, B"
		SelectorRelation &items = Add("list_items", {"item_id", "item_text", "descendant_count"});
		std::vector<const Node *> item_nodes;
		for (const Node &c : nodes_) {
			const Node *s = c.has_parent ? ById(c.parent_id) : nullptr;
			if (s && s->type == "selectors" && c.type != ",") {
				items.rows.push_back({Cell::Int(c.node_id), Cell::Text(c.name), Cell::Int(c.descendant_count)});
				item_nodes.push_back(&c);
			}
		}
		SelectorRelation &lf = Add("list_filters", {"item_id", "item_text", "type_filter", "name_filter",
		                                            "class_filter", "unsupported"});
		for (const Node *i : item_nodes) {
			OptText type_filter, name_filter, class_filter;
			bool unsupported = false;
			for (const Node &n : nodes_) {
				if (n.node_id < i->node_id || n.node_id > i->node_id + i->descendant_count) continue;
				if (n.type == "tag_name" && !type_filter.set) type_filter = OptText(n.name);
				if (n.type == "id_name" && !name_filter.set) name_filter = OptText(n.name);
				if (n.type == "class_name" && !class_filter.set) class_filter = OptText(n.name);
				unsupported = unsupported || !IsSimpleItemType(n.type);
			}
			lf.rows.push_back({Cell::Int(i->node_id), Cell::Text(i->name), ToCell(type_filter), ToCell(name_filter),
			                   ToCell(class_filter), Cell::Bool(unsupported)});
		}
	}
};

} // namespace

SelectorModel BuildSelectorModel(const std::vector<SelectorNode> &nodes) {
	return ModelBuilder(nodes).Build();
}

} // namespace duckdb
