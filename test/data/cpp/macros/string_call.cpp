// read_ast names the declaration below `string` (its type), so the callee
// `string(...)` shares the definition's name. The callee is a reference.
void copy_type(const char *raw) {
	string type_copy = string(raw);
}
