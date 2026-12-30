# Blood Node Types

> Blood language node type mappings for AST semantic extraction

## Other Node Types

| Node Type | Semantic Type | Name Extraction | Description |
|-----------|---------------|-----------------|-------------|
| `source_file` | DEFINITION_MODULE | NONE | Blood language node type mappings for AST semantic extraction |
| `manifest_item` | ORGANIZATION_CONTAINER | NONE |  |
| `shebang` | METADATA_DIRECTIVE | NODE_TEXT |  |
| `namespace_item` | DEFINITION_MODULE | CUSTOM |  |
| `fn_item` | DEFINITION_FUNCTION \| Function::REGULAR | CUSTOM |  |
| `struct_item` | DEFINITION_CLASS \| Class::REGULAR | CUSTOM |  |
| `enum_item` | DEFINITION_CLASS \| Class::ENUM | CUSTOM |  |
| `trait_item` | DEFINITION_CLASS \| Class::ABSTRACT | CUSTOM |  |
| `impl_item` | DEFINITION_CLASS \| Class::REGULAR | CUSTOM |  |
| `type_item` | DEFINITION_CLASS \| Class::ALIAS | CUSTOM |  |
| `const_item` | DEFINITION_VARIABLE \| Variable::IMMUTABLE | CUSTOM |  |
| `service_item` | DEFINITION_CLASS \| Class::ABSTRACT | CUSTOM |  |
| `layer_item` | DEFINITION_CLASS \| Class::REGULAR | CUSTOM |  |
| `bundle_item` | DEFINITION_CLASS \| Class::ALIAS | CUSTOM |  |
| `test_item` | DEFINITION_FUNCTION \| Function::REGULAR | CUSTOM |  |
| `visibility` | METADATA_ANNOTATION | NODE_TEXT |  |
| `attribute` | METADATA_ANNOTATION | CUSTOM |  |
| `attribute_argument` | METADATA_ANNOTATION | NONE |  |
| `pin` | METADATA_ANNOTATION | NODE_TEXT |  |
| `variant` | DEFINITION_VARIABLE \| Variable::IMMUTABLE | CUSTOM |  |
| `field` | DEFINITION_VARIABLE \| Variable::FIELD | CUSTOM |  |
| `let_member` | DEFINITION_VARIABLE \| Variable::FIELD | CUSTOM |  |
| `parameters` | ORGANIZATION_LIST \| Organization::COLLECTION | NONE |  |
| `parameter` | DEFINITION_VARIABLE \| Variable::PARAMETER | CUSTOM |  |
| `closure_parameter` | DEFINITION_VARIABLE \| Variable::PARAMETER | CUSTOM |  |
| `block_params` | ORGANIZATION_LIST \| Organization::COLLECTION | NONE |  |
| `let_statement` | DEFINITION_VARIABLE \| Variable::MUTABLE | CUSTOM |  |
| `loop_state` | DEFINITION_VARIABLE \| Variable::MUTABLE | CUSTOM |  |
| `dollar_hole` | PATTERN_TEMPLATE | CUSTOM |  |
| `requires_clause` | METADATA_ANNOTATION | NONE |  |
| `ensures_clause` | METADATA_ANNOTATION | NONE |  |
| `needs_clause` | METADATA_ANNOTATION | NONE |  |
| `fails_clause` | METADATA_ANNOTATION | NONE |  |
| `where_clause` | METADATA_ANNOTATION | NONE |  |
| `from_clause` | METADATA_ANNOTATION | NONE |  |
| `brace_list` | ORGANIZATION_LIST \| Organization::COLLECTION | NONE |  |
| `type_parameters` | ORGANIZATION_LIST \| Organization::COLLECTION | NONE |  |
| `type_parameter` | TYPE_GENERIC | CUSTOM |  |
| `type_arguments` | TYPE_GENERIC | NONE |  |
| `provide_expr` | ORGANIZATION_BLOCK \| Organization::SEQUENTIAL | NONE |  |
| `scalar_type` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `type_path` | TYPE_REFERENCE | NODE_TEXT |  |
| `type_segment` | TYPE_REFERENCE | NODE_TEXT |  |
| `self_type` | TYPE_REFERENCE | NODE_TEXT |  |
| `array_type` | TYPE_COMPOSITE | NONE |  |
| `slice_type` | TYPE_COMPOSITE | NONE |  |
| `tuple_type` | TYPE_COMPOSITE | NONE |  |
| `dyn_type` | TYPE_COMPOSITE | NONE |  |
| `view_type` | TYPE_COMPOSITE | NONE |  |
| `fn_type` | TYPE_COMPOSITE | NONE |  |
| `closure_type` | TYPE_COMPOSITE | NONE |  |
| `pipe_closure_type` | TYPE_COMPOSITE | NONE |  |
| `single_closure_type` | TYPE_COMPOSITE | NONE |  |
| `closure_type_parameter` | TYPE_COMPOSITE | NONE |  |
| `call_expr` | COMPUTATION_CALL \| Call::FUNCTION | CUSTOM |  |
| `generic_call_expr` | COMPUTATION_CALL \| Call::FUNCTION | CUSTOM |  |
| `call_block_expr` | COMPUTATION_CALL \| Call::FUNCTION | CUSTOM |  |
| `construct_expr` | COMPUTATION_CALL \| Call::CONSTRUCTOR | CUSTOM |  |
| `member_expr` | COMPUTATION_ACCESS | CUSTOM |  |
| `applied_member_expr` | COMPUTATION_ACCESS | CUSTOM |  |
| `applied_head` | COMPUTATION_ACCESS | NONE |  |
| `index_expr` | COMPUTATION_ACCESS | NONE |  |
| `field_initializer` | COMPUTATION_ACCESS | CUSTOM |  |
| `argument` | COMPUTATION_ACCESS | CUSTOM |  |
| `tuple_index` | NAME_ATTRIBUTE | NODE_TEXT |  |
| `binary_expr` | OPERATOR_ARITHMETIC \| Arithmetic::BINARY | NONE |  |
| `unary_expr` | OPERATOR_ARITHMETIC \| Arithmetic::UNARY | NONE |  |
| `assignment_expr` | OPERATOR_ASSIGNMENT \| Assignment::SIMPLE | NONE |  |
| `cast_expr` | COMPUTATION_EXPRESSION | NONE |  |
| `question_expr` | COMPUTATION_EXPRESSION | NONE |  |
| `quote_expr` | COMPUTATION_EXPRESSION | NONE |  |
| `quote_open` | PARSER_SYNTAX | NODE_TEXT |  |
| `spread` | COMPUTATION_EXPRESSION | NONE |  |
| `comprehension` | TRANSFORM_ITERATION | NONE |  |
| `closure` | COMPUTATION_CLOSURE \| Function::LAMBDA | NONE |  |
| `primary` | COMPUTATION_EXPRESSION | NONE |  |
| `implicit_variant` | NAME_QUALIFIED | NODE_TEXT |  |
| `block` | ORGANIZATION_BLOCK \| Organization::SEQUENTIAL | NONE |  |
| `statement` | ORGANIZATION_BLOCK \| Organization::SEQUENTIAL | NONE |  |
| `if_expr` | FLOW_CONDITIONAL \| Conditional::BINARY | NONE |  |
| `match_expr` | FLOW_CONDITIONAL \| Conditional::MULTIWAY | NONE |  |
| `match_arm` | FLOW_CONDITIONAL \| Conditional::MULTIWAY | NONE |  |
| `for_expr` | FLOW_LOOP \| Loop::ITERATOR | NONE |  |
| `while_expr` | FLOW_LOOP \| Loop::CONDITIONAL | NONE |  |
| `loop_expr` | FLOW_LOOP \| Loop::INFINITE | NONE |  |
| `repeat_expr` | FLOW_LOOP \| Loop::COUNTER | NONE |  |
| `break_expr` | FLOW_JUMP \| Jump::BREAK | NONE |  |
| `continue_expr` | FLOW_JUMP \| Jump::CONTINUE | NONE |  |
| `return_expr` | FLOW_JUMP \| Jump::RETURN | NONE |  |
| `defer_statement` | FLOW_JUMP | NONE |  |
| `assert_expr` | ERROR_THROW | NONE |  |
| `fail_expr` | ERROR_THROW | NONE |  |
| `try_expr` | ERROR_TRY | NONE |  |
| `try_result_expr` | ERROR_TRY | NONE |  |
| `catch_expr` | ERROR_CATCH | NONE |  |
| `catch_arm` | ERROR_CATCH | NONE |  |
| `scope_expr` | FLOW_SYNC | NONE |  |
| `fork_expr` | FLOW_SYNC | NONE |  |
| `race_expr` | FLOW_SYNC | NONE |  |
| `all_expr` | FLOW_SYNC | NONE |  |
| `with_timeout_expr` | FLOW_SYNC | NONE |  |
| `identifier` | NAME_IDENTIFIER | NODE_TEXT |  |
| `raw_identifier` | NAME_IDENTIFIER | NODE_TEXT |  |
| `self` | NAME_IDENTIFIER | NODE_TEXT |  |
| `path` | NAME_QUALIFIED | NODE_TEXT |  |
| `path_segment` | NAME_IDENTIFIER | NODE_TEXT |  |
| `interpolation_name` | NAME_IDENTIFIER | NODE_TEXT |  |
| `interpolation_expression` | COMPUTATION_EXPRESSION | NONE |  |
| `number` | LITERAL_NUMBER | NODE_TEXT |  |
| `string` | LITERAL_STRING \| String::TEMPLATE | NODE_TEXT |  |
| `block_string` | LITERAL_STRING \| String::LITERAL | NODE_TEXT |  |
| `raw_string` | LITERAL_STRING \| String::RAW | NODE_TEXT |  |
| `bytes_string` | LITERAL_STRING \| String::LITERAL | NODE_TEXT |  |
| `c_string` | LITERAL_STRING \| String::LITERAL | NODE_TEXT |  |
| `char` | LITERAL_STRING \| String::LITERAL | NODE_TEXT |  |
| `string_content` | LITERAL_STRING \| String::LITERAL | NODE_TEXT |  |
| `escape_sequence` | LITERAL_STRING \| String::LITERAL | NODE_TEXT |  |
| `string_dollar` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `string_dollar_raw` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `boolean` | LITERAL_ATOMIC | NODE_TEXT |  |
| `unit` | LITERAL_ATOMIC | NODE_TEXT |  |
| `list_expr` | LITERAL_STRUCTURED \| Structured::SEQUENCE | NONE |  |
| `tuple_expr` | LITERAL_STRUCTURED \| Structured::SEQUENCE | NONE |  |
| `map_literal` | LITERAL_STRUCTURED \| Structured::MAPPING | NONE |  |
| `map_entry` | LITERAL_STRUCTURED \| Structured::MAPPING | NONE |  |
| `line_comment` | METADATA_COMMENT | NODE_TEXT |  |
| `doc_comment` | METADATA_COMMENT | NODE_TEXT |  |
| `ERROR` | PARSER_SYNTAX | NODE_TEXT |  |
| `Package` | METADATA_DIRECTIVE | NODE_TEXT |  |
| `Workspace` | METADATA_DIRECTIVE | NODE_TEXT |  |
| `namespace` | DEFINITION_MODULE | NODE_TEXT |  |
| `fn` | DEFINITION_FUNCTION | NODE_TEXT |  |
| `test` | DEFINITION_FUNCTION | NODE_TEXT |  |
| `struct` | DEFINITION_CLASS | NODE_TEXT |  |
| `enum` | DEFINITION_CLASS | NODE_TEXT |  |
| `trait` | DEFINITION_CLASS | NODE_TEXT |  |
| `impl` | DEFINITION_CLASS | NODE_TEXT |  |
| `service` | DEFINITION_CLASS | NODE_TEXT |  |
| `layer` | DEFINITION_CLASS | NODE_TEXT |  |
| `bundle` | DEFINITION_CLASS | NODE_TEXT |  |
| `type` | DEFINITION_CLASS | NODE_TEXT |  |
| `const` | DEFINITION_VARIABLE | NODE_TEXT |  |
| `let` | DEFINITION_VARIABLE | NODE_TEXT |  |
| `pub` | METADATA_ANNOTATION | NODE_TEXT |  |
| `priv` | METADATA_ANNOTATION | NODE_TEXT |  |
| `extern` | EXTERNAL_FOREIGN | NODE_TEXT |  |
| `shareable` | METADATA_ANNOTATION | NODE_TEXT |  |
| `linear` | METADATA_ANNOTATION | NODE_TEXT |  |
| `prop` | METADATA_ANNOTATION | NODE_TEXT |  |
| `mut` | METADATA_ANNOTATION | NODE_TEXT |  |
| `move` | METADATA_ANNOTATION | NODE_TEXT |  |
| `default` | METADATA_ANNOTATION | NODE_TEXT |  |
| `needs` | METADATA_ANNOTATION | NODE_TEXT |  |
| `fails` | METADATA_ANNOTATION | NODE_TEXT |  |
| `requires` | METADATA_ANNOTATION | NODE_TEXT |  |
| `ensures` | METADATA_ANNOTATION | NODE_TEXT |  |
| `where` | METADATA_ANNOTATION | NODE_TEXT |  |
| `from` | METADATA_ANNOTATION | NODE_TEXT |  |
| `provide` | FLOW_SYNC | NODE_TEXT |  |
| `scope` | FLOW_SYNC | NODE_TEXT |  |
| `fork` | FLOW_SYNC | NODE_TEXT |  |
| `race` | FLOW_SYNC | NODE_TEXT |  |
| `race_ok` | FLOW_SYNC | NODE_TEXT |  |
| `all` | FLOW_SYNC | NODE_TEXT |  |
| `with_timeout` | FLOW_SYNC | NODE_TEXT |  |
| `if` | FLOW_CONDITIONAL | NODE_TEXT |  |
| `else` | FLOW_CONDITIONAL | NODE_TEXT |  |
| `match` | FLOW_CONDITIONAL | NODE_TEXT |  |
| `for` | FLOW_LOOP | NODE_TEXT |  |
| `while` | FLOW_LOOP | NODE_TEXT |  |
| `loop` | FLOW_LOOP | NODE_TEXT |  |
| `in` | FLOW_LOOP | NODE_TEXT |  |
| `return` | FLOW_JUMP | NODE_TEXT |  |
| `break` | FLOW_JUMP | NODE_TEXT |  |
| `continue` | FLOW_JUMP | NODE_TEXT |  |
| `defer` | FLOW_JUMP | NODE_TEXT |  |
| `errdefer` | ERROR_FINALLY | NODE_TEXT |  |
| `try` | ERROR_TRY | NODE_TEXT |  |
| `catch` | ERROR_CATCH | NODE_TEXT |  |
| `fail` | ERROR_THROW | NODE_TEXT |  |
| `assert` | ERROR_THROW | NODE_TEXT |  |
| `as` | COMPUTATION_EXPRESSION | NODE_TEXT |  |
| `is` | OPERATOR_COMPARISON | NODE_TEXT |  |
| `quote` | PARSER_SYNTAX | NODE_TEXT |  |
| `dyn` | TYPE_COMPOSITE | NODE_TEXT |  |
| `view` | TYPE_COMPOSITE | NODE_TEXT |  |
| `bool` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `str` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `i8` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `i16` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `i32` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `i64` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `u8` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `u16` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `u32` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `u64` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `f16` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `f32` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `f64` | TYPE_PRIMITIVE | NODE_TEXT |  |
| `true` | LITERAL_ATOMIC | NODE_TEXT |  |
| `false` | LITERAL_ATOMIC | NODE_TEXT |  |
| `{` | PARSER_DELIMITER | NODE_TEXT |  |
| `}` | PARSER_DELIMITER | NODE_TEXT |  |
| `(` | PARSER_DELIMITER | NODE_TEXT |  |
| `)` | PARSER_DELIMITER | NODE_TEXT |  |
| `[` | PARSER_DELIMITER | NODE_TEXT |  |
| `]` | PARSER_DELIMITER | NODE_TEXT |  |
| `;` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `,` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `:` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `::` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `.` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `..` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `...` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `..=` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `->` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `=>` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `@` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `$` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `?` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `??` | PARSER_PUNCTUATION | NODE_TEXT |  |
| `=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `+=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `-=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `*=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `/=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `%=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `&=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `\|=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `^=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `<<=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `>>=` | OPERATOR_ASSIGNMENT | NODE_TEXT |  |
| `+` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `-` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `*` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `/` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `%` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `&` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `\|` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `^` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `~` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `<<` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `>>` | OPERATOR_ARITHMETIC | NODE_TEXT |  |
| `==` | OPERATOR_COMPARISON | NODE_TEXT |  |
| `!=` | OPERATOR_COMPARISON | NODE_TEXT |  |
| `<` | OPERATOR_COMPARISON | NODE_TEXT |  |
| `<=` | OPERATOR_COMPARISON | NODE_TEXT |  |
| `>` | OPERATOR_COMPARISON | NODE_TEXT |  |
| `>=` | OPERATOR_COMPARISON | NODE_TEXT |  |
| `&&` | OPERATOR_LOGICAL | NODE_TEXT |  |
| `\|\|` | OPERATOR_LOGICAL | NODE_TEXT |  |
| `!` | OPERATOR_LOGICAL | NODE_TEXT |  |

---

*Generated from `blood_types.def`*
