#pragma once

// SelectorModel: a parsed CSS selector as plain C++ data (tracker/features/046).
//
// The model mirrors the selector relations of the ast_select_from macro
// (css_selectors.sql, the `sel_*` CTEs and the relations derived from them).
// It holds NO SQL text, and nothing that builds it may emit SQL: a native
// executor must be able to read the same model. This header and
// selector_model.cpp include nothing from DuckDB.

#include <cstdint>
#include <string>
#include <vector>

namespace duckdb {

//! One node of the parsed selector: a row of the macro's `sel` relation.
struct SelectorNode {
	int64_t node_id = 0;
	bool has_parent = false;
	int64_t parent_id = 0;
	std::string type;
	std::string name;
	int64_t depth = 0;
	int64_t sibling_index = 0;
	int64_t descendant_count = 0;
	bool has_peek = false;
	std::string peek;
};

//! One value of a model row. SQL NULL is Kind::Null.
struct SelectorCell {
	enum class Kind : uint8_t { Null, Int, Bool, Text };
	Kind kind = Kind::Null;
	int64_t int_value = 0;
	bool bool_value = false;
	std::string text_value;

	static SelectorCell Null() {
		return SelectorCell();
	}
	static SelectorCell Int(int64_t v) {
		SelectorCell c;
		c.kind = Kind::Int;
		c.int_value = v;
		return c;
	}
	static SelectorCell Bool(bool v) {
		SelectorCell c;
		c.kind = Kind::Bool;
		c.bool_value = v;
		return c;
	}
	static SelectorCell Text(std::string v) {
		SelectorCell c;
		c.kind = Kind::Text;
		c.text_value = std::move(v);
		return c;
	}
};

using SelectorRow = std::vector<SelectorCell>;

//! One relation of the model: named columns and rows. Row order carries no meaning.
struct SelectorRelation {
	std::string name;
	std::vector<std::string> columns;
	std::vector<SelectorRow> rows;
};

struct SelectorModel {
	//! In the order of the macro, which is the order of ast_selector_model.
	std::vector<SelectorRelation> relations;
};

//! Build the model from the parse of one selector (the css nodes, in node_id order).
//! Never throws for a malformed selector: validation is a separate step.
SelectorModel BuildSelectorModel(const std::vector<SelectorNode> &nodes);

} // namespace duckdb
