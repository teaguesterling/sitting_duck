// The specialising SQL generator of ast_select_from (tracker/features/046, #160 phase 2a).
//
// The macro plans every block of its text for every call, and that planning is 0.86 s of the call.
// This backend emits the same SQL with the selector relations as constants and the blocks that the
// selector does not use as empty stubs or left out. Every block it keeps is copied from the macro
// text by scripts/gen_select_blocks.py (select_blocks_gen.hpp); the C++ holds no block body.
// Rows are equal to the unguarded macro's: see test/sql/ast_select_from_specialised.test.

#include "select_specialise.hpp"
#include "select_blocks_gen.hpp"

#include <cctype>

namespace duckdb {

namespace {

const SelectorRelation *FindRelation(const SelectorModel &model, const std::string &name) {
	for (auto &relation : model.relations) {
		if (relation.name == name) {
			return &relation;
		}
	}
	return nullptr;
}

//! The value of one column in the first row of a relation. NULL when the relation, the column or the row is absent.
SelectorCell FirstCell(const SelectorModel &model, const std::string &relation, const std::string &column) {
	auto rel = FindRelation(model, relation);
	if (!rel || rel->rows.empty()) {
		return SelectorCell::Null();
	}
	for (size_t i = 0; i < rel->columns.size(); i++) {
		if (rel->columns[i] == column) {
			return rel->rows[0][i];
		}
	}
	return SelectorCell::Null();
}

bool HasRows(const SelectorModel &model, const std::string &relation) {
	auto rel = FindRelation(model, relation);
	return rel && !rel->rows.empty();
}

std::string Quote(const std::string &s) {
	std::string out = "'";
	for (auto c : s) {
		out += c == '\'' ? "''" : std::string(1, c);
	}
	return out + "'";
}

//! A model value as a SQL literal, cast to `type`.
std::string Literal(const SelectorCell &cell, const char *type) {
	std::string value;
	switch (cell.kind) {
	case SelectorCell::Kind::Null:
		value = "NULL";
		break;
	case SelectorCell::Kind::Int:
		value = std::to_string(cell.int_value);
		break;
	case SelectorCell::Kind::Bool:
		value = cell.bool_value ? "true" : "false";
		break;
	case SelectorCell::Kind::Text:
		value = Quote(cell.text_value);
		break;
	}
	return "CAST(" + value + " AS " + type + ")";
}

std::string Upper(std::string s) {
	for (auto &c : s) {
		c = char(std::toupper(static_cast<unsigned char>(c)));
	}
	return s;
}

std::string RootType(const SelectorModel &model) {
	auto cell = FirstCell(model, "root_type", "type");
	return cell.kind == SelectorCell::Kind::Text ? cell.text_value : "";
}

//! Check 16 (call_name_binding_validation) reads the source. With no :has, :not or attribute, it
//! fires only for a call class together with a #name.
bool NeedsCallNameCheck(const SelectorModel &model) {
	auto cls = FirstCell(model, "simple_class", "class_filter");
	auto id = FirstCell(model, "simple_id", "name_filter");
	if (cls.kind != SelectorCell::Kind::Text || id.kind != SelectorCell::Kind::Text) {
		return false;
	}
	auto name = Upper(cls.text_value);
	return name == "CALL" || name == "INVOKE" || name == "COMPUTATION_CALL";
}

//! `name AS (SELECT CAST(NULL AS type) AS col, ... WHERE false)`: an empty relation with the block's columns.
std::string StubBlock(const select_blocks::StubBlock &stub) {
	std::string sql = std::string(stub.block) + " AS (SELECT ";
	for (int i = 0; i < stub.count; i++) {
		sql += std::string(i ? ", " : "") + "CAST(NULL AS " + stub.columns[i].type + ") AS " + stub.columns[i].name;
	}
	return sql + " WHERE false)";
}

std::string Stub(const char *block) {
	for (auto &stub : select_blocks::STUBS) {
		if (std::string(stub.block) == block) {
			return StubBlock(stub);
		}
	}
	return "";
}

//! `name AS (SELECT CAST(v AS VARCHAR) AS col)`: a one-row relation of the model.
std::string ConstantRow(const SelectorModel &model, const std::string &relation, const std::string &column) {
	return relation + " AS (SELECT " + Literal(FirstCell(model, relation, column), "VARCHAR") + " AS " + column + ")";
}

std::string ListFiltersBlock(const SelectorModel &model) {
	auto rel = FindRelation(model, "list_filters");
	std::string sql = "list_filters AS (SELECT ";
	const char *types[] = {"BIGINT", "VARCHAR", "VARCHAR", "VARCHAR", "VARCHAR", "BOOLEAN"};
	for (size_t i = 0; i < rel->columns.size(); i++) {
		sql +=
		    std::string(i ? ", " : "") + "CAST(c" + std::to_string(i) + " AS " + types[i] + ") AS " + rel->columns[i];
	}
	sql += " FROM (VALUES ";
	for (size_t r = 0; r < rel->rows.size(); r++) {
		sql += std::string(r ? ", (" : "(");
		for (size_t i = 0; i < rel->rows[r].size(); i++) {
			sql += std::string(i ? ", " : "") + Literal(rel->rows[r][i], types[i]);
		}
		sql += ")";
	}
	sql += ") v(";
	for (size_t i = 0; i < rel->columns.size(); i++) {
		sql += std::string(i ? ", c" : "c") + std::to_string(i);
	}
	return sql + "))";
}

//! sel_props: one row of constants. The combinator columns are NULL for a simple selector.
std::string SelPropsBlock(const SelectorModel &model, bool guarded) {
	auto type_filter = FirstCell(model, "simple_type", "type_filter");
	auto like = type_filter;
	if (like.kind == SelectorCell::Kind::Text) {
		like = SelectorCell::Text(like.text_value + "_%");
	}
	std::string sql = "sel_props AS (SELECT ";
	bool first = true;
	for (auto column : select_blocks::SEL_PROPS_COLUMNS) {
		std::string name = column;
		std::string value;
		if (name == "sel_type") {
			value = Literal(FirstCell(model, "root_type", "type"), "VARCHAR");
		} else if (name == "type_filter") {
			value = Literal(type_filter, "VARCHAR");
		} else if (name == "type_filter_like") {
			value = Literal(like, "VARCHAR");
		} else if (name == "name_filter") {
			value = Literal(FirstCell(model, "simple_id", "name_filter"), "VARCHAR");
		} else if (name == "class_filter") {
			value = Literal(FirstCell(model, "simple_class", "class_filter"), "VARCHAR");
		} else if (name == "validations_ok") {
			value = guarded ? "(SELECT ok FROM selector_guard)" : "true";
		} else if (name == "has_nth_in_doc") {
			value = "false";
		} else {
			value = "CAST(NULL AS VARCHAR)"; // the combinator steps: none in a simple selector
		}
		sql += std::string(first ? "" : ", ") + value + " AS " + name;
		first = false;
	}
	return sql + ")";
}

//! selector_guard: the data checks that this selector needs, in the legacy guard's order.
std::string GuardBlock(const std::vector<std::string> &checks) {
	std::string coalesce;
	for (auto &check : checks) {
		coalesce += std::string(coalesce.empty() ? "" : ", ") + "(SELECT msg FROM " + check + ")";
	}
	if (checks.size() > 1) {
		coalesce = "COALESCE(" + coalesce + ")";
	}
	return "selector_guard AS (SELECT CASE WHEN m IS NOT NULL THEN error(m) ELSE true END AS ok FROM (SELECT " +
	       coalesce + " AS m))";
}

std::string ReplaceAll(std::string text, const std::string &from, const std::string &to) {
	size_t at = 0;
	while ((at = text.find(from, at)) != std::string::npos) {
		text.replace(at, from.size(), to);
		at += to.size();
	}
	return text;
}

} // namespace

bool IsSimpleSelector(const SelectorModel &model) {
	auto root = RootType(model);
	if (root != "tag_name" && root != "id_selector" && root != "class_selector" && root != "selectors") {
		return false;
	}
	// A feature outside 2a leaves a row in one of these relations.
	for (auto relation : {"has_conditions", "not_has_conditions", "not_simple_conditions", "attr_conditions",
	                      "pseudo_classes", "combinator_steps"}) {
		if (HasRows(model, relation)) {
			return false;
		}
	}
	return FirstCell(model, "pseudo_element", "element_name").kind == SelectorCell::Kind::Null;
}

bool SpecialiseSelect(const SelectorModel &model, const std::string &source_literal, std::string &sql) {
	sql.clear();
	if (!IsSimpleSelector(model)) {
		return false;
	}
	const bool is_list = RootType(model) == "selectors";
	const bool call_check = NeedsCallNameCheck(model);

	std::vector<std::string> blocks;
	blocks.push_back(ReplaceAll(select_blocks::AST_BLOCK, "@SOURCE@", source_literal));
	if (call_check) {
		// Check 16 reads simple_class, simple_id and three relations that are empty here.
		blocks.push_back(ConstantRow(model, "simple_class", "class_filter"));
		blocks.push_back(ConstantRow(model, "simple_id", "name_filter"));
		for (auto stub : {"attr_conditions", "has_conditions", "not_has_conditions"}) {
			blocks.push_back(Stub(stub));
		}
		blocks.push_back(select_blocks::CALL_NAME_BINDING_BLOCK);
		// The guard holds the data checks this selector needs. Check 15 (a [peek] attribute) is outside 2a.
		blocks.push_back(GuardBlock({"call_name_binding_validation"}));
	}
	blocks.push_back(SelPropsBlock(model, call_check));
	if (is_list) {
		blocks.push_back(ListFiltersBlock(model));
	}
	blocks.push_back(std::string("matched_base AS (\n") +
	                 (is_list ? select_blocks::BASE_LIST_ARM : select_blocks::BASE_SIMPLE_ARM) + "\n)");
	blocks.push_back("matched_raw AS (SELECT a.* FROM matched_base a)");
	blocks.push_back(Stub("pseudo_classes"));
	blocks.push_back(select_blocks::IN_DOC_BLOCK);
	blocks.push_back(select_blocks::MATCHED_BLOCK);
	blocks.push_back(Stub("pseudo_element"));

	sql = "WITH\n";
	for (size_t i = 0; i < blocks.size(); i++) {
		sql += blocks[i] + (i + 1 < blocks.size() ? ",\n" : "\n");
	}
	sql += select_blocks::TAIL_SELECT;
	return true;
}

} // namespace duckdb
