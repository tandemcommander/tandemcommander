# R5 T2/T3: a write run OUTSIDE GcCredWants / GcMayRunSsh (checkout, reset) reaches ssh through
# (a) a partial clone's lazy fetch and (b) a Git LFS smudge; with the no-session environment of
# GcEnvironment ssh sends empty passwords. The Git arguments mirror GcFullArgs for a gccWrite run.
R5=/c/Users/pavel/AppData/Local/Temp/claude/s/475274651813/scratchpad/audit/R5
. "$R5/env.sh"
W="$R5/t2"
rm -rf "$W"; mkdir -p "$W"; cd "$W" || exit 1
git config --global user.name r5; git config --global user.email r5@example.invalid
git config --global init.defaultBranch main
GIT_LFS_SKIP_SMUDGE=0 git lfs install --skip-repo >/dev/null 2>&1   # filter.lfs.* into the private global config (Git for Windows has them in its system config)

# --- (a) partial clone ----------------------------------------------------------------------------
git init -q src && cd src
git config uploadpack.allowFilter true; git config uploadpack.allowAnySHA1InWant true
echo one > a.txt; git add a.txt; git commit -qm one
git checkout -qb other; echo two-on-other > b.txt; git add b.txt; git commit -qm two
git checkout -q main; cd ..
git clone -q --no-local --filter=blob:none "file://$W/src" pc 2>&1
git -C pc remote set-url origin ssh://alice@127.0.0.1:22922/repo.git
: > "$R5/srv.log"
echo "== (a) checkout other in the partial clone (as the plug-in: gccWrite, no session)"
timeout 120 git --no-pager --literal-pathspecs -c core.quotePath=false -C pc checkout other 2>&1 | grep -v "post-quantum\|store now\|pq.html"
echo "exit=${PIPESTATUS[0]}"
echo "-- server log:"; cat "$R5/srv.log"

# --- (b) LFS smudge -------------------------------------------------------------------------------
cd "$W"
git init -q lsrc && cd lsrc
git lfs track "*.bin" >/dev/null; git add .gitattributes; git commit -qm attrs
head -c 2000 /dev/urandom > big.bin; git add big.bin; git commit -qm lfs
cd ..
GIT_LFS_SKIP_SMUDGE=1 git clone -q "file://$W/lsrc" lc 2>&1
git -C lc remote set-url origin ssh://alice@127.0.0.1:22922/repo.git
rm -f lc/big.bin
: > "$R5/srv.log"
echo "== (b) reset --hard in the LFS clone (smudge of big.bin, objects not local)"
timeout 180 git --no-pager --literal-pathspecs -c core.quotePath=false -C lc reset --hard 2>&1 | grep -v "post-quantum\|store now\|pq.html" | head -20
echo "exit=${PIPESTATUS[0]}"
echo "-- server log:"; cat "$R5/srv.log"
