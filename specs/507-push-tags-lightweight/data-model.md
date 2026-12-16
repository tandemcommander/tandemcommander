# Data model - 507

No stored data changes (no registry value, no file). In-memory only:

- `CSalGitPushTagPlan` (`src/common/salgitrules.h`): `Mode` (none / explicit / exclude / too many),
  `Args` (the tag refspecs to append), `Count` (the chosen tags). Built by
  `SalGitPushTagPlan(all, chosen, budget)` - pure.
- `SalGitPushNewTags(output)` -> the names Git reports as `[new tag]` (pure).
- `CSalGitFailKind::sgfTagExists` - the headline kind of a tag clash; `Text` = the tag name.
- `CGcJobStep::ReportsTags` -> `CGcRunStep::ReportsTags`: the step's new tags are named at the end.
- `CGcOpRun::TagsPushed` (`std::vector<std::wstring>`): the names, set by `FinishRun` on a success.
