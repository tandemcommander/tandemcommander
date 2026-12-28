# Contract: the simulated device (addition to 433, Debug build only)

`TC_WPD_FAKE_DEVICE=<folder>` as in `specs/433-portables-file-ops/contracts/fake-device.md`. New in 562:

- **While it is set, no real device is listed or opened** (the Windows device manager is not even created).
- `TC_WPD_FAKE_CONTROL=<file>`: text lines `key=value`, read again whenever the file changes, also while the program runs.

| Key | Meaning |
|---|---|
| `delay.<request>` | milliseconds each such request takes |
| `hang` | comma-separated requests that do not return while they are named there |
| `cancel=1` | `IPortableDevice::Cancel` ends hanging and slow requests with `ERROR_CANCELLED` (default 0: the driver ignores it) |
| `bulk=0` | no `IPortableDevicePropertiesBulk` |
| `gone=1` | every request fails with `ERROR_DEVICE_NOT_CONNECTED` |

Requests: `open`, `enum` (one `Next`), `props` (one `GetValues`), `bulk` (one bulk request), `stream` (`GetStream` of the content), `read` (one `Read`),
`write` (one `Write`), `thumb` (`GetStream` of a preview), `resource` (the icon of the device), `change` (create, delete, rename, commit).
A call of `Cancel` is logged as `cancel`. In the answer of a bulk request the objects `~failprops*` and `~bulkgap*` are missing.

- `TC_WPD_FAKE_LOG=<file>`: one line per request: `<ms since start> <thread id> <request> <name or count>`.
- Previews: the file `.~fakethumb\<name>` (exactly the name of the file, any picture inside) beside a file is its `WPD_RESOURCE_THUMBNAIL` (names beginning `.~fake` are not listed).
