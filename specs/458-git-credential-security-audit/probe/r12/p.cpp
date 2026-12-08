#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <chrono>
#include "salgitcred.h"
int main(){
  for (size_t n : {4096u, 16384u, 65536u}) {
    std::string s = "commit abc\n    ";
    while (s.size() < n) s += "x: 1: ";
    s += "\n";
    auto t = std::chrono::steady_clock::now();
    std::string r = SalGitLogExcerpt(s, 16*1024);
    printf("%zu B line -> log excerpt %.0f ms (kept %zu)\n", n, std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count(), r.size());
  }
}
