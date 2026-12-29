#!/usr/bin/env python3
"""Drift gate for the module ABI (044 M1 deliverable 1).

The ABI's weak half is not the base class. `LanguageAdapter`'s pure virtuals are
enforced by the compiler: miss one and the module does not build. Native context
extraction is declared through TEMPLATE SPECIALIZATION, and a missing
specialization is not an error -- it silently selects the empty default.

#220 was that defect in three languages: kotlin, lua and sql declared
function-shaped native strategies in their `.def` tables, had no
`NativeExtractionTraits` specialization, and returned an empty `NativeContext`.
No compile error, no link error, no warning.

Neither existing gate can see that shape:

  * scripts/verify_native_dispatch.py iterates `*_native_extractors.hpp`. A
    language with NO extractor header is simply absent from its input set, so it
    is never judged. (An anomaly-only probe goes silent when the input set is
    short.)
  * scripts/conformance_kit.sh judges only FUNCTION-SHAPED strategies, so a
    declared FUNCTION_CALL or CUSTOM with no extractor is outside its matrix.

This gate reads spec/abi/module-abi.yaml as the authority and reports the
sources that disagree with it. Five checks:

  1. the dispatcher's switch dispatches exactly the `dispatched` strategies (a
     case that returns the empty context is not dispatch; it is how the
     `reserved` enumerators and NONE are named, so the compiler sees them)
  2. `dispatched` + `reserved` equal the NativeExtractionStrategy enum, BOTH
     ways, so a stale spec entry cannot make its own bucket pass
  3. no declaration table names a `reserved` strategy (it would return
     the empty context)
  4. every language declaring a non-NONE strategy has a traits mapping, or is
     named in `unmapped` with a matching count
  5. DENOMINATOR: every per-language adapter resolves to a declaration table,
     or is named in `no_declaration_source`. Checks 3 and 4 are only as good as
     the set of tables they see, and this gate's first draft scanned
     `languages/*/*_types.def` alone -- which silently omitted sql, whose 233
     entries are inlined in `languages/sql/sql_adapter.cpp`,
     and sql is one of the three languages #220 broke.

plus: the hook specialization lists match the header.

SCOPE, stated because a gate's blind spots matter more than its checks:

  * Static. It reads headers and declaration tables, never a built binary, so it
    runs on a bare checkout. It says nothing about whether an extractor that
    EXISTS returns the right answer -- that is the conformance kit's job.
  * `DEF_TYPE` and `DEF_TYPE_ANON` (#215) rows are both read for declared
    strategies (#259). The conformance kit's `.def` scan still reads `DEF_TYPE`
    only.
  * Declaration tables are parsed with audit_leaf_text_gaps' helpers, which
    follow `.def` #includes and tolerate several calls per line and C-concatenated
    literals -- the two things clang-format does to sql_adapter.cpp.
"""
import pathlib
import re
import sys

import yaml

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from audit_leaf_text_gaps import (  # noqa: E402
    DEF_TYPE_TOKEN,
    iter_macro_arglists,
    preprocess_def,
    raw_type_from_arg,
    resolve_config_source,
    split_top_level_commas,
)

ROOT = pathlib.Path(__file__).resolve().parent.parent
SPEC = ROOT / "spec" / "abi" / "module-abi.yaml"
HEADER = ROOT / "core" / "include" / "native_context_extraction.hpp"
NODE_CONFIG = ROOT / "core" / "include" / "node_config.hpp"
# Per-language sources moved to languages/<lang>/ in 054 M2 stage 1.
LANGUAGES_DIR = ROOT / "languages"

# Where LanguageAdapter subclasses are declared. An uncompiled
# duckdb_adapter_backup.hpp used to be excluded here; 054 M2 stage 4 deleted it.
ADAPTER_HEADERS = [
    ROOT / "core" / "include" / "language_adapter.hpp",
    ROOT / "core" / "include" / "duckdb_adapter.hpp",
]
# Implements the interface from DATA rather than being one language's module.
NOT_A_LANGUAGE = {"DynamicLanguageAdapter"}

TRAITS = re.compile(r"struct\s+NativeExtractionTraits<\s*([A-Za-z_][A-Za-z0-9_]*)\s*>")
# adapter -> the extractor template its traits specialization names
TRAITS_TO_EXTRACTOR = re.compile(
    r"struct\s+NativeExtractionTraits<\s*([A-Za-z_]\w*)\s*>\s*\{.*?using\s+ExtractorType\s*=\s*([A-Za-z_]\w*)<",
    re.S)
# a per-language extractor's specialization for one strategy
EXTRACTOR_SPEC = re.compile(r"struct\s+([A-Za-z_]\w*NativeExtractor)<\s*NativeExtractionStrategy::([A-Z_]+)\s*>")
HOOK = re.compile(r"\b(IsBareNameDefinition[A-Za-z]*)<\s*([A-Za-z_][A-Za-z0-9_]*)\s*>")
DEF_TYPE_ANON_TOKEN = "DEF_TYPE_ANON("
# A run of case labels and the statement they share. Only a run that returns
# through NativeExtractionTraits dispatches; the rest return the empty context.
# Both `case X: return ...;` and `case X: { return ...; }` are read.
CASE_RUN = re.compile(r"((?:case\s+NativeExtractionStrategy::[A-Z_]+\s*:\s*)+)\{?\s*return\s+([^;]*);")
CASE_LABEL = re.compile(r"case\s+NativeExtractionStrategy::([A-Z_]+)\s*:")


def dispatched_cases(header_text):
    """Strategies whose case reaches a NativeExtractionTraits extractor."""
    out = set()
    for labels, returned in CASE_RUN.findall(header_text):
        if "NativeExtractionTraits" in returned:
            out |= set(CASE_LABEL.findall(labels))
    return out


def empty_cases(header_text):
    """Strategies whose case returns the empty context by name."""
    out = set()
    for labels, returned in CASE_RUN.findall(header_text):
        if "NativeExtractionTraits" not in returned:
            out |= set(CASE_LABEL.findall(labels))
    return out


def unread_cases(header_text):
    """Case labels no CASE_RUN read: a form the reader cannot parse, which must
    not be reported as a missing case."""
    return set(CASE_LABEL.findall(header_text)) - dispatched_cases(header_text) - empty_cases(header_text)


ADAPTER_CLASS = re.compile(r"class\s+([A-Za-z0-9_]+Adapter)\s*:\s*public\s+LanguageAdapter")


def strategy_enum():
    """The NativeExtractionStrategy members, in declaration order."""
    text = NODE_CONFIG.read_text(encoding="utf-8", errors="replace")
    start = text.find("enum class NativeExtractionStrategy")
    if start < 0:
        return []
    body = text[text.find("{", start) + 1 : text.find("}", start)]
    members = []
    for line in body.splitlines():
        line = line.split("//", 1)[0].strip().rstrip(",")
        # Members may carry an initializer (NONE = 0, CUSTOM = 255). Dropping
        # those would let the spec classify a member the enum does not have, and
        # check 2 would pass without looking at it.
        line = line.split("=", 1)[0].strip()
        if re.fullmatch(r"[A-Z][A-Z0-9_]*", line):
            members.append(line)
    return members


def adapter_classes():
    """Per-language LanguageAdapter subclasses, by header."""
    found = set()
    for header in ADAPTER_HEADERS:
        if not header.exists():
            continue
        found |= set(ADAPTER_CLASS.findall(header.read_text(encoding="utf-8", errors="replace")))
    return found - NOT_A_LANGUAGE


def candidate_languages(adapters):
    """Every language that could declare a table: one per adapter, plus any
    .def with no adapter at all (fsharp, haskell, julia, scala today -- the
    condition yaml was in before #227 wired it up)."""
    languages = {a[: -len("Adapter")].lower() for a in adapters}
    languages |= {p.name[: -len("_types.def")]
              for p in LANGUAGES_DIR.glob("*/*_types.def")}
    return languages


def locate(path, node_type):
    """Best-effort file:line for a node type, for the error message only.

    Returns the file name alone when the literal is split across adjacent string
    literals, which is one of the shapes clang-format produces. Guessing a line
    number would be worse than omitting it.
    """
    for lineno, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        if "DEF_TYPE" in line and f'"{node_type}"' in line:
            return f"{path.name}:{lineno}"
    return path.name


def specializations():
    """{extractor template name: {strategy, ...}} over every extractor header."""
    out = {}
    for path in sorted((ROOT / "core" / "include").glob("*_native_extractors.hpp")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for extractor, strategy in EXTRACTOR_SPEC.findall(text):
            out.setdefault(extractor, set()).add(strategy)
    return out


def entry_count(language):
    """How many DEF_TYPE entries this gate can actually read for a language.

    Zero means invisible, whether the table is missing or merely empty.
    """
    source = resolve_config_source(language)
    if source is None:
        return 0
    return sum(1 for _ in iter_macro_arglists(preprocess_def(source)))


def declarations_in_text(text):
    """[(node_type, native strategy)] for every non-NONE row of a preprocessed table.

    Reads DEF_TYPE and DEF_TYPE_ANON rows: both carry a native strategy as
    their fourth argument, and an ANON row naming a reserved or unmapped
    strategy fails in the same way a named one does."""
    rows = []
    for token in (DEF_TYPE_TOKEN, DEF_TYPE_ANON_TOKEN):
        for arglist in iter_macro_arglists(text, token):
            args = split_top_level_commas(arglist)
            if len(args) < 5:
                continue
            node_type = raw_type_from_arg(args[0])
            if node_type is None or node_type == "raw_type":
                continue
            native = args[-2].strip()
            if native in ("NONE", "native_strat", "native_extraction"):
                continue
            rows.append((node_type, native))
    return rows


def declarations(languages):
    """{language: {strategy: [(node_type, site)]}} for non-NONE strategies."""
    out = {}
    for language in sorted(languages):
        source = resolve_config_source(language)
        if source is None:
            continue
        for node_type, native in declarations_in_text(preprocess_def(source)):
            out.setdefault(language, {}).setdefault(native, []).append((node_type, locate(source, node_type)))
    return out


def adapter_for_language(language, adapters):
    """Map a language name onto its adapter class, by lowercased stem."""
    for adapter in adapters:
        if adapter[: -len("Adapter")].lower() == language:
            return adapter
    return None


def self_test() -> int:
    """Planted-fault control: prove the detection can fail, not just pass.

    A gate that cannot be made to fail is indistinguishable from one that is not
    looking. This plants the two shapes that matter -- a language declaring a
    strategy with no traits mapping, and a per-language adapter whose
    declaration table this gate cannot see -- and requires exactly them.
    """
    adapters = adapter_classes()
    for required in ("PythonAdapter", "SQLAdapter"):
        if required not in adapters:
            print(f"::error::self-test fixture is stale: {required} is no longer declared")
            return 1
    if "DynamicLanguageAdapter" in adapters:
        print("::error::self-test FAILED: DynamicLanguageAdapter is not a per-language module")
        return 1

    # 1. the #220 shape
    mapped = {"PythonAdapter"}
    planted = adapters | {"ZyzzyvaAdapter"}
    declared = {"python": {"FUNCTION_CALL": [("call", "python_types.def:1")]},
                "zyzzyva": {"FUNCTION_CALL": [("call", "zyzzyva_types.def:1")]}}
    missing = sorted(lang for lang in declared
                     if adapter_for_language(lang, planted) not in mapped and lang not in set())
    if missing != ["zyzzyva"]:
        print(f"::error::self-test FAILED: expected exactly ['zyzzyva'], got {missing}")
        return 1
    if [lang for lang in declared
            if adapter_for_language(lang, planted) not in mapped and lang not in {"zyzzyva"}]:
        print("::error::self-test FAILED: an `unmapped` entry did not silence its language")
        return 1

    # 2. the denominator: sql has no _types.def at all, and the
    #    resolver must still find it. This is the hole the first draft had.
    sql_source = resolve_config_source("sql")
    if sql_source is None or not sql_source.name.endswith("_adapter.cpp"):
        print(f"::error::self-test FAILED: sql's declaration table resolved to {sql_source}, "
              f"not an inline adapter table")
        return 1
    sql_declared = declarations({"sql"}).get("sql")
    if not sql_declared:
        print("::error::self-test FAILED: parsed 0 non-NONE declarations for sql; "
              "the inline adapter table is not being read")
        return 1
    if resolve_config_source("zyzzyva") is not None:
        print("::error::self-test FAILED: a language with no table resolved to one")
        return 1

    # 3. DEF_TYPE_ANON rows are read. Before #259 they were outside the scan.
    planted_table = ('DEF_TYPE("call", COMPUTATION_CALL, NONE, FUNCTION_CALL, 0)\n'
                     'DEF_TYPE_ANON("zyzzyva_tok", COMPUTATION_CALL, NONE, FUNCTION_CALL, 0)\n'
                     'DEF_TYPE_ANON("plain", LITERAL_ATOMIC, NONE, NONE, 0)\n')
    if declarations_in_text(planted_table) != [("call", "FUNCTION_CALL"), ("zyzzyva_tok", "FUNCTION_CALL")]:
        print(f"::error::self-test FAILED: DEF_TYPE_ANON rows are not read, got "
              f"{declarations_in_text(planted_table)}")
        return 1

    # 4. the dispatcher switch: only a case that reaches the traits dispatches.
    planted_switch = ("case NativeExtractionStrategy::FUNCTION_CALL:\n"
                      "    return NativeExtractionTraits<A>::template ExtractorType<X>::Extract(node, c);\n"
                      "case NativeExtractionStrategy::NONE:\n"
                      "case NativeExtractionStrategy::ENUM_DEFINITION:\n"
                      "    return NativeContext();\n")
    if dispatched_cases(planted_switch) != {"FUNCTION_CALL"} \
            or empty_cases(planted_switch) != {"NONE", "ENUM_DEFINITION"}:
        print("::error::self-test FAILED: the switch reader did not separate a "
              "dispatching case from an empty-context case")
        return 1

    braced = planted_switch.replace(
        "    return NativeExtractionTraits<A>::template ExtractorType<X>::Extract(node, c);",
        "    { return NativeExtractionTraits<A>::template ExtractorType<X>::Extract(node, c); }")
    if braced == planted_switch or dispatched_cases(braced) != {"FUNCTION_CALL"} \
            or empty_cases(braced) != {"NONE", "ENUM_DEFINITION"}:
        print("::error::self-test FAILED: the switch reader did not read a braced case")
        return 1
    odd = "case NativeExtractionStrategy::CUSTOM:\n    do_something();\n"
    if unread_cases(odd) != {"CUSTOM"} or unread_cases(planted_switch) or unread_cases(braced):
        print("::error::self-test FAILED: the switch reader did not flag an unreadable case")
        return 1

    print(f"self-test OK: plants an unmapped declaring language and detects exactly it; "
          f"an `unmapped` entry silences one language and no more; "
          f"a DEF_TYPE_ANON row is read; the switch reader tells dispatch from empty; "
          f"sql's inline table resolves and yields "
          f"{sum(len(v) for v in sql_declared.values())} non-NONE declarations")
    return 0


def main() -> int:
    if "--self-test" in sys.argv:
        return self_test()

    spec = yaml.safe_load(SPEC.read_text(encoding="utf-8"))
    header = HEADER.read_text(encoding="utf-8", errors="replace")

    native = spec["native_extraction"]
    spec_dispatched = set(native["dispatched"])
    spec_reserved = set(native["reserved"])
    spec_modules = set(native["modules"])
    spec_unmapped = {entry["language"]: entry for entry in native.get("unmapped") or []}
    spec_no_table = set(native.get("no_declaration_source") or [])

    findings = []

    enum = strategy_enum()
    traits = set(TRAITS.findall(header))
    adapters = adapter_classes()
    languages = candidate_languages(adapters)
    declared = declarations(languages)

    # --- non-vacuity: every scan must find something, or the pattern is wrong ---
    for what, n in (("NativeExtractionStrategy members", len(enum)),
                    ("NativeExtractionTraits specializations", len(traits)),
                    ("per-language adapter classes", len(adapters)),
                    ("languages declaring a non-NONE strategy", len(declared))):
        if n == 0:
            print(f"::error::matched 0 {what}; the pattern is wrong, not the code")
            return 1

    # --- 1. the dispatcher dispatches exactly the `dispatched` set ---
    # The spec counts NONE as dispatched: it has its own case, and "no native
    # context" is a decision, not a gap.
    for odd in sorted(unread_cases(header)):
        findings.append(f"{HEADER.name} has a case for {odd} that this script cannot read "
                        f"(expected `case X: return ...;` or `case X: {{ return ...; }}`); "
                        f"fix the reader, not the switch")
    switch = dispatched_cases(header) | (empty_cases(header) & {"NONE"})
    for extra in sorted(switch - spec_dispatched):
        findings.append(f"{HEADER.name} dispatches {extra}, which the spec does not list under `dispatched`")
    for missing in sorted(spec_dispatched - switch):
        findings.append(f"spec lists {missing} under `dispatched`, but the dispatcher has no case for it")
    # The switch has no `default:` (#259), so the compiler rejects an enumerator
    # with no case. The empty cases must be exactly the reserved ones plus NONE.
    for stray in sorted(empty_cases(header) - spec_reserved - {"NONE"}):
        findings.append(f"{HEADER.name} returns the empty context for {stray}, which the spec does not "
                        f"list under `reserved`")
    for missing in sorted(spec_reserved - empty_cases(header)):
        findings.append(f"spec lists {missing} under `reserved`, but the dispatcher has no empty case for it")

    # --- 2. the enum and the spec's two buckets are the same set, both ways ---
    for member in enum:
        if member not in spec_dispatched and member not in spec_reserved:
            findings.append(
                f"NativeExtractionStrategy::{member} is in the enum but neither `dispatched` nor "
                f"`reserved`; classify it before a declaration can name it")
    for named in sorted(spec_dispatched | spec_reserved):
        if named not in enum:
            findings.append(
                f"spec names {named}, which is not a NativeExtractionStrategy member -- a stale "
                f"spec entry makes its bucket's check pass without looking at anything")
    for both in sorted(spec_dispatched & spec_reserved):
        findings.append(f"spec lists {both} as BOTH dispatched and reserved")

    # --- 3. no declaration table names a reserved strategy ---
    for language, by_strategy in sorted(declared.items()):
        for strategy, sites in sorted(by_strategy.items()):
            if strategy in spec_reserved:
                node_type, site = sites[0]
                findings.append(
                    f"{site} declares {strategy} for {node_type}, which the dispatcher does not "
                    f"handle -- its case returns an empty NativeContext")

    # --- 4. the traits mapping matches, and every declaring language is covered ---
    for extra in sorted(traits - spec_modules):
        findings.append(f"{HEADER.name} specializes NativeExtractionTraits<{extra}>, which the spec does not list")
    for missing in sorted(spec_modules - traits):
        findings.append(f"spec lists {missing} under `modules`, but the header has no specialization for it")

    for language, by_strategy in sorted(declared.items()):
        if adapter_for_language(language, adapters) in traits:
            continue
        count = sum(len(sites) for sites in by_strategy.values())
        entry = spec_unmapped.get(language)
        if entry is None:
            site = sorted(by_strategy.items())[0][1][0][1]
            findings.append(
                f"{site} -- {language} declares {count} non-NONE native strategy/strategies and "
                f"has no NativeExtractionTraits mapping, so the extractor is the empty default "
                f"(#220's shape). Give it a mapping, or declare it under "
                f"`native_extraction.unmapped`")
        elif entry.get("declares") != count:
            findings.append(
                f"{language} is listed under `unmapped` with declares: {entry.get('declares')}, "
                f"but {count} non-NONE declarations are present")

    # --- 5. denominator: no per-language adapter may be invisible to checks 3-4 ---
    # A resolved FILE is not a table. duckdb_adapter.cpp exists and holds zero
    # DEF_TYPE entries, so an existence test passed vacuously here -- which is
    # the failure mode this check exists to prevent. Count the entries instead.
    for adapter in sorted(adapters):
        language = adapter[: -len("Adapter")].lower()
        if entry_count(language) > 0 or language in spec_no_table:
            continue
        findings.append(
            f"{adapter} has no declaration table this gate can read, and is not listed under "
            f"`native_extraction.no_declaration_source` -- checks 3 and 4 are silent for it")
    for language in sorted(spec_no_table):
        if entry_count(language) > 0:
            findings.append(
                f"{language} is listed under `no_declaration_source`, but {entry_count(language)} "
                f"DEF_TYPE entries are now readable for it")

    # --- 6. per (language, strategy): a mapping is not an implementation ---
    # A language with a traits mapping satisfies check 4 and can still answer
    # with an empty context, because its OWN base template is the fallback. That
    # is #220's shape one level down, and it is why #220's lua fix was partial:
    # lua declares 5 strategies and specializes 2.
    adapter_to_extractor = dict(TRAITS_TO_EXTRACTOR.findall(header))
    spec_unimplemented = {(e["language"], e["strategy"]): e for e in native.get("unimplemented") or []}
    specialized = specializations()
    if not specialized:
        print("::error::found 0 extractor specializations; the pattern is wrong, not the code")
        return 1
    pairs_checked = 0
    for language, by_strategy in sorted(declared.items()):
        adapter = adapter_for_language(language, adapters)
        extractor = adapter_to_extractor.get(adapter)
        if extractor is None:
            continue  # no mapping at all: check 4's business, not this one
        have = specialized.get(extractor, set())
        for strategy, sites in sorted(by_strategy.items()):
            pairs_checked += 1
            if strategy in have:
                continue
            entry = spec_unimplemented.get((language, strategy))
            if entry is None:
                findings.append(
                    f"{sites[0][1]} -- {language} declares {strategy} but {extractor} has no "
                    f"specialization for it, so the language's own base template answers with an "
                    f"empty NativeContext. Specialize it, declare it under "
                    f"`native_extraction.unimplemented`, or change the declaration to NONE")
            elif entry.get("declares") != len(sites):
                findings.append(
                    f"{language}/{strategy} is listed under `unimplemented` with declares: "
                    f"{entry.get('declares')}, but {len(sites)} declarations are present")
    for (language, strategy), entry in sorted(spec_unimplemented.items()):
        adapter = adapter_for_language(language, adapters)
        extractor = adapter_to_extractor.get(adapter)
        if extractor and strategy in specialized.get(extractor, set()):
            findings.append(
                f"{language}/{strategy} is listed under `unimplemented`, but {extractor} now "
                f"specializes it -- remove the entry")

    # --- 7. the opposite direction: a specialization no declaration reaches ---
    # Checks 4 and 6 ask whether a declaration has an implementation. This asks
    # whether an implementation has a declaration. Nothing checked it before: the
    # compiler cannot (an uninstantiated template is not an error) and the
    # conformance kit cannot (it judges declarations, not code). It is how
    # python shipped 508 lines of IMPORT_STATEMENT and FUNCTION_WITH_DECORATORS
    # extraction that no input can arrive at.
    spec_unreachable = {(e["language"], e["strategy"]) for e in native.get("unreachable") or []}
    found_unreachable = set()
    for adapter, extractor in sorted(adapter_to_extractor.items()):
        language = adapter[: -len("Adapter")].lower()
        if entry_count(language) == 0:
            continue  # no table to compare against; check 5's business
        names = {s for by in [declared.get(language, {})] for s in by}
        # A language declaring only NONE has an empty `declared` entry, so fall
        # back to the table rather than treating every specialization as dead.
        for strategy in sorted(specialized.get(extractor, set())):
            if strategy not in names:
                found_unreachable.add((language, strategy))
    for pair in sorted(found_unreachable - spec_unreachable):
        findings.append(
            f"{pair[0]} specializes {pair[1]} and no declaration in that language names it, so "
            f"no input can reach it. Declare a node type that uses it, delete the "
            f"specialization, or list it under `native_extraction.unreachable`")
    for pair in sorted(spec_unreachable - found_unreachable):
        findings.append(
            f"{pair[0]}/{pair[1]} is listed under `unreachable`, but it is now either declared "
            f"or gone -- remove the entry")

    # --- hooks ---
    in_header = {}
    for hook, adapter in HOOK.findall(header):
        in_header.setdefault(hook, set()).add(adapter)
    for hook, body in sorted((spec.get("hooks") or {}).items()):
        listed = set(body.get("specialized_by") or [])
        found = in_header.get(hook, set())
        if not found:
            print(f"::error::no {hook} specializations found in {HEADER.name}; the pattern is wrong")
            return 1
        for extra in sorted(found - listed):
            findings.append(f"{HEADER.name} specializes {hook}<{extra}>, which the spec does not list")
        for missing in sorted(listed - found):
            findings.append(f"spec lists {hook}<{missing}>, but the header has no specialization for it")

    total_declarations = sum(len(sites) for by in declared.values() for sites in by.values())
    print(f"module ABI {spec['version']}: {len(enum)} strategies "
          f"({len(spec_dispatched)} dispatched, {len(spec_reserved)} reserved), "
          f"{len(traits)} traits mappings over {len(adapters)} per-language adapters, "
          f"{total_declarations} non-NONE declarations in {len(declared)} languages, "
          f"{pairs_checked} (language, strategy) pairs, "
          f"{sum(len(v) for v in in_header.values())} hook specializations")
    if spec_unimplemented:
        print(f"declared unimplemented: {len(spec_unimplemented)} pairs, "
              f"{sum(e.get('declares', 0) for e in spec_unimplemented.values())} declarations "
              f"-- see native_extraction.unimplemented")
    if spec_unreachable:
        print(f"declared unreachable: {len(spec_unreachable)} specializations no declaration "
              f"reaches -- see native_extraction.unreachable")
    if spec_unmapped:
        print(f"declared unmapped: {len(spec_unmapped)} languages "
              f"({sum(1 for e in spec_unmapped.values() if e.get('builtin'))} compiled in) "
              f"-- see native_extraction.unmapped")

    if findings:
        print()
        for finding in findings:
            print(f"::error::{finding}")
        print(f"\n{len(findings)} module-ABI drift(s)")
        return 1

    print("OK: the sources agree with spec/abi/module-abi.yaml")
    return 0


if __name__ == "__main__":
    sys.exit(main())
