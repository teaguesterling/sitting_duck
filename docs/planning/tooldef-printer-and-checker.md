# sitting_duck as the printer and checker for generated tool code

Status: design note, 2026-12-29. Draft direction. Written by Claude (Fable) for Teague.

## Context

`tooldef` (a working name) is a planned way to write an API tool once, as restricted Python, and generate bash, TypeScript, Rust and Python from it. The translation from the Python form to each target is tooldef's job. sitting_duck has two possible parts.

## Part 1: checker (works with the read side today)

Parse each generated file and assert its structure with SQL. Examples for bash: each `curl` call passes the auth header on a file descriptor; no secret appears in argv; each function ends in the expected decode step.

## Part 2: printer (needs the unparse fix)

A back end could build a target-language tree and print it with `ast_unparse_from`. That needs one property that does not hold in v1.23.2:

**The unparser adds no whitespace inside a string, a template string, a bash word or a process substitution.**

Measured with `ast_unparse_code` on v1.23.2, DuckDB v2.0.1:

```
bash in : curl -s -H @<(bearer) "$MGMT/models/$1/unload_candidate" | jq '.data'
bash out: curl -s -H @ <( bearer) " $MGMT /models/ $1 /unload_candidate" | jq '.data'

ts in   : fetch(`${MGMT}/models/${m}/unload_candidate`,{headers:H})
ts out  : fetch(` ${ MGMT}/models/${ m}/unload_candidate`, {headers: H})

rust in : format!("{}/models/{}/unload_candidate",MGMT,m)
rust out: format ! ("{}/models/{}/unload_candidate", MGMT, m)
```

The bash and TypeScript outputs change the URL. The Rust output stays correct.

## Not sitting_duck's job

A pass from a tree of one language to a tree of another. tooldef owns that step.
