# blood — built-in language module for sitting_duck.
#
# Declared here so that the language is one unit: its adapter translation
# unit, its tree-sitter parser sources and its adapter class name. The
# ADAPTER path is relative to THIS file, so the directory stays
# self-describing when M3 extracts languages/ into its own repository.
#
# cmake/BuiltinLanguages.cmake includes this file and owns registration
# order; this file must declare exactly one language, named `blood`.
#
# The grammar has an external scanner (string contents, raw strings and the
# no-newline `[` token), so scanner.c is listed beside parser.c.

sitting_duck_language(blood BloodAdapter TS
    ADAPTER blood_adapter.cpp
    PARSERS tree-sitter-blood/src/parser.c
            tree-sitter-blood/src/scanner.c)
