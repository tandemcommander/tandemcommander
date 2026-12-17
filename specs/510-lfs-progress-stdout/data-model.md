# Data model - 510

- **CSalGitProgressLine** (unchanged fields): `IsProgress`, `Server`, `Phase`, `Name`, `Percent`,
  `Done`, `Total`, `Amount`, `Rate`, `Finished`.
- **CSalGitPhase**: + `sgphLfsCheckout` ("Checking out LFS objects"), appended before `sgphCount`.
- **LFS meter phases**: `sgphLfsDownload`, `sgphLfsUpload`, `sgphLfsCheckout` (`SalGitPhaseIsLfs`).
- **Run snapshot** `CGcRunSnap.Line`: set from a piece of either stream that passes
  `SalGitProgressForStatusStream(piece, err)`; reset at each step's start (unchanged).
