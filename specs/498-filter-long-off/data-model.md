# Data model - 498 filter-long-off

No new data. The existing values, with their capacity:

| Value | Where | Capacity | Change |
|---|---|---|---|
| Panel filter text | `CMaskGroup::MasksString`; registry `<Left|Right> Panel\Filter` (REG_SZ, UTF-8) | 1000 bytes + zero (`MAX_GROUPMASK`) | now read back whole at start (was 259) |
| Panel filter on/off | `FilterEnabled`; registry `Enable Filter` (DWORD) | - | none |
| Tab filter text | `CSalTabRecord::FilterMasks`; registry `...\Tabs\<n>\Filter` | 1001 (`SAL_TAB_FILTER_MAX`) | none |
| Filter history | `Configuration.FilterHistory[15]`; registry key `Filter History` | heap, any length | none |

Validation: the dialog accepts a field text of at most 1000 UTF-8 bytes in both modes; with "Use
filter" the text must also be a valid mask group (feature 392's check, unchanged).
