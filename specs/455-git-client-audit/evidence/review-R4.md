# R4 parsers / pure rules - report essentials

F1 sev7 CONFIRMED: CGcResult::Message (gcprocess.cpp:263-282) drops every line where SalGitParseProgress(line).Valid (salgitparse.h:972) - that parser accepts any line containing ": ", so fatal:/error:/hint:/CONFLICT lines vanish. Feeds run->Message + headline (gcprogress.cpp:1985; SalGitFailureHeadline never sees fatal), gcops.cpp:728/730 op errors, diff window LoadError, history/refs load errors, discovery, config/remote dialogs. User sees empty message or stray line ('a.txt', 'To https://...').
Fix: filter with SalGitProgressClassify(line).IsProgress (451 classifier); move filter into pure helper with saltests (fatal: X survives; 'Receiving objects:  45% (1/2)' dropped).

F2 sev7 CONFIRMED: salgitgraph.h:70-153 CSalGitGraph::Add - parent never shown keeps lane open forever; first-parent view (git log --first-parent prints all parents) and --author/--grep filters: 10,000 merges -> 10,001 lanes, 363 MB, 1.5 s on UI thread; Load more quadratic; uint16_t From/To/Width/SegCount wrap past 65535. Fed from gcframe.cpp:860 with q.FirstParent/q.Author/q.Message (gcgit.cpp:556-568).
Fix: pass only Parents[0] when FirstParent; filtered views: no lanes / add with no parents / close lanes not met in N rows; guard >65535 lanes.
Test: saltests 10,000 synthetic first-parent merges -> max Row.Width small; SalGitGraphCheck.

F3 sev5 CONFIRMED: user i18n.commitEncoding / i18n.logOutputEncoding not neutralised (GcGlobalOptions gcprocess.cpp:103-122). commit -F - stores 'encoding cp1250' header with UTF-8 bytes (mojibake permanently); log/show output cp1250 decoded as UTF-8 -> U+FFFD; amend pre-fill (gccommands.cpp:1578) loses characters. Writers gccommands.cpp:369,2094,2864. Readers gcgit.cpp:503,554.
Fix: -c i18n.commitEncoding=UTF-8 -c i18n.logOutputEncoding=UTF-8 in GcGlobalOptions.

F4 sev4 CONFIRMED: diff of a conflicted file (diff --cc, @@@ hunks) -> SalGitParseUnifiedDiff Hunks=0 -> gcdiffwnd.cpp:406 IDS_DF_NODIFF 'no differences'. salgitpatch.h:71 SalGitParseHunkHeader requires "@@ -".
Fix: detect diff --cc/--combined, show raw read-only or diff another way.

F5 sev4 CONFIRMED: 0x1e (RS) in author/committer name or subject - record dropped (commit vanishes, parent becomes a tip) or subject truncated; stash list same (salgitparse.h:634 SALGIT_LOG_FORMAT %x1e terminator, 697-724 splitter, 437 stash; gcgit.cpp:480).
Fix: -z / %x00 with fixed field count (NUL cannot be in fields). Test: saltests splitter with 0x1e in fields.

F6 sev3 CONFIRMED: diff.srcPrefix/diff.dstPrefix (git>=2.45) not neutralised (gcprocess.cpp:113-115 only noprefix/mnemonicPrefix): partial stage applies to wrong path or fails. Fix: --default-prefix on diff/show (git 2.41 has it) or -c diff.srcPrefix=a/ -c diff.dstPrefix=b/.

Minor: TAB appended to ---/+++ paths with space (cosmetic); --fixed-strings with message filter makes author filter fixed too.
Sound: status v2, for-each-ref odd names, ASan fuzz of all parsers (no OOB/hang), LC_ALL=C, GIT_CONFIG_* dropped, color off, quotePath, showSignature, push rejected, FETCH_HEAD, pull config, progress classify, URL redaction, stash pop.
Coverage gaps: Message() filter, combined diffs, graph width, separators in fields, prefix settings.
