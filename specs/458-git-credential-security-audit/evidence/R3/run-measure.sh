#!/bin/sh
# R3: Git's credential requests and prompts for the URL shapes of the audit (private environment,
# 127.0.0.1 servers only). Output: measure.log
cd "$(dirname "$0")" || exit 1
rm -f helper.log measure.log srv.log
for u in "https://example.com:443/x.git" "http://example.com:80/x.git" "https://User%40Corp.com@Example.COM/Org/x.git" \
         "https://git%68ub.com/a%20b/" "https://[fe80::1%25eth0]:8443/x" "https://example.com./x" "https://a@b@example.com/x"; do
  echo "######## credential fill url=$u" >> helper.log
  printf 'url=%s\n\n' "$u" | ./genv.sh credential fill >/dev/null 2>&1
done
(timeout 120 python -I srv.py 18631 401 --log srv.log >/dev/null 2>&1 &)
(timeout 120 python -I srv.py 18632 redir http://localhost:18631 --log srv.log >/dev/null 2>&1 &)
(timeout 120 python -I srv.py 18633 redir401 http://localhost:18631 --log srv.log >/dev/null 2>&1 &)
(timeout 120 python -I srv.py 18634 401then403 --log srv.log >/dev/null 2>&1 &)
sleep 2
for u in "http://127.0.0.1:18632/x.git" "http://127.0.0.1:18633/x.git" "http://User%40Corp.com@127.0.0.1:18631/x.git" \
         "http://LOCALHOST:18631/x.git" "http://127.0.0.1:18634/x.git"; do
  echo "######## ls-remote $u" >> helper.log
  ./genv.sh ls-remote "$u" > o.txt 2>&1
  cat o.txt >> helper.log
done
{ cat helper.log; echo "------ server log"; cat srv.log; } > measure.log
cat measure.log
