# Data model - 483

No stored data changes. The one entity is the existing trust finding:

| Field | Meaning | Change |
|---|---|---|
| Key | `hook:<file name on disk>` for a hook, the configuration key for a key | none (the name is not rewritten) |
| Value | `<size>:<last write>` for a hook, the key's value | none |
| Where | `""` or the submodule path | none |

The stored trust value (hash of the findings) differs for a repository that holds a mixed-case hook
or one of the three rider keys: that repository is asked again - the intended effect.
