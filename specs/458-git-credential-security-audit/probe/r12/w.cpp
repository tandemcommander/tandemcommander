#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include "salgitcred.h"
#include "salgitprogress.h"
int main(){
  CSalGitOutputBuffer b;
  b.AddCommand("> git fetch origin");
  b.Add("From https://h/x", false, true);
  b.Add("   1111111..2222222  main       -> origin/main", false, true);
  b.AddCommand("> git merge --ff-only origin/main");
  b.Add("Updating 1111111..2222222", false, false);
  b.Add("Fast-forward", false, false);
  b.Add(" src/a.c | 2 +-", false, false);
  b.Add("lint: 3 problems", false, true);
  b.Add("C:/Users/John Doe/my repo/scripts/post-merge.sh: line 1: nosuchtool_y: command not found", false, true);
  printf("%s\n----\n", b.Text().c_str());
  CSalGitOutputBuffer c;
  c.AddCommand("> git rebase main");
  c.Add("error: unable to start 'show' for object 'abc123'", false, true);
  c.Add("Receiving objects:  50% (1/2)", true, true);
  c.Add("hint: Resolve all conflicts manually, mark them as resolved with", false, true);
  c.Add("fatal: could not apply 1234567... msg", false, true);
  printf("%s\n", c.Text().c_str());
}
