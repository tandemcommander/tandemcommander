# Data model

No stored value is added or changed. Facts read once per session: installed (kind), administrator, multi-session host.

| installed | all users | administrator | multi-session | notify only |
|---|---|---|---|---|
| no | - | - | - | no (cannot update itself anyway, 421) |
| yes | yes | yes | no | no |
| yes | yes | no | no | **yes** |
| yes | no | any | no | no |
| yes | any | any | yes | **yes** |
