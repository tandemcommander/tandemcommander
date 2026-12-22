# Data model

`code-page-lines.tsv`, one row per source line that names the system code page (`CP_ACP`, `GetACP`, `CP_THREAD_ACP`):
`file`, `function or context`, `count`, `kind` (name / data / fallback / text / ascii / limit / not built), `what`,
`under 65001` (same / misread / n.a.), `removed by` (a backlog item, this feature, or `-`).
