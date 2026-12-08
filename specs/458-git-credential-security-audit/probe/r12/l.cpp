#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "salgitcred.h"
#include "salgitprogress.h"
int main(int, char** argv){
  std::ifstream f(argv[1], std::ios::binary); std::stringstream ss; ss << f.rdbuf(); std::string err = ss.str();
  std::string log = SalGitLogExcerpt(err, 64*1024), msg = SalGitRunMessage(err, "", false);
  CSalGitOutputBuffer b; size_t p=0; while (p<err.size()){ size_t e=err.find('\n',p); if(e==std::string::npos)e=err.size(); b.Add(err.substr(p,e-p),false,true); p=e+1; }
  printf("--log:\n%s\n--message:\n%s\n--window:\n%s\n", log.c_str(), msg.c_str(), b.Text().c_str());
  printf("leaks: log=%d message=%d window=%d\n", log.find("SEKRET77")!=std::string::npos, msg.find("SEKRET77")!=std::string::npos, b.Text().find("SEKRET77")!=std::string::npos);
}
