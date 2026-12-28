# Data model: 562

| Entity | Fields | Rules |
|---|---|---|
| Lane | device id, kind (main / preview), queue, thread, connection, state | one thread; state `live` -> `left` (never back); a left lane's result is dropped |
| Task | function, result, cancel flag, progress, done event | owns all its data; the waiting side may go away |
| Connection | device, content, properties, resources, bulk | lives on the lane's thread only; closed after 60 s without work, after an error and after a cancel |
| Waiter | text, wait window, cancelled | one per user action; a cancel ends all its later reading requests; restoring requests still run |
| Listing | items (id, name, type, size, times, attributes) | complete or an error |
| Temporary copy | key, safe name, read-only file | made only from a complete transfer of the size the device reports |

States of a wait: `running` -> `done`; `running` -> `cancelling` (the device is asked to cancel) -> `done` or, after 3 s (a changing request 15 s), `left`.
