// reviewer round 12: the bounds - the log excerpt's cut, an interleaved stdout line in the window, the 64-line caps
#include <windows.h>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include "salgitcred.h"
#include "salgitprogress.h"

static int Has(const std::string& s) { return s.find("SEKRET77") != std::string::npos; }

int main()
{
    // 1 the log excerpt is cut at the end of the line the 64 KiB limit falls in: the command's first line lies
    //   inside it, bash's marker line (which makes the scan hide it) after it
    std::string noise;
    while (noise.size() < 64 * 1024 - 60)
        noise += "Entering 'sub/module-with-a-long-name'\n";
    noise.resize(64 * 1024 - 40, 'x');
    noise += "\n";
    std::string err = noise + "export TOK=SEKRET77 # " + std::string(80, '-') + "\nnosuchprog: line 2: nosuchprog: command not found\n";
    std::string log = SalGitLogExcerpt(err, 64 * 1024);
    printf("1 excerpt-cut: log=%d (full text redacted: %d) message=%d tail=[%s]\n", Has(log), Has(SalGitRedact(err)),
           Has(SalGitRunMessage(err, "", false)), log.substr(log.size() > 60 ? log.size() - 60 : 0).c_str());

    // 2 the window: a stdout line arrives (the other reader thread) between the command's two stderr lines
    {
        CSalGitOutputBuffer b;
        b.AddCommand("> git pull");
        b.Add("export TOK=SEKRET77", false, true);
        b.Add("Updating 1111111..2222222", false, false);
        b.Add("nosuchprog: line 2: nosuchprog: command not found", false, true);
        CSalGitOutputBuffer c; // control: no stdout line between
        c.AddCommand("> git pull");
        c.Add("export TOK=SEKRET77", false, true);
        c.Add("nosuchprog: line 2: nosuchprog: command not found", false, true);
        printf("2 window-interleaved: leak=%d (control without the stdout line: %d)\n", Has(b.Text()), Has(c.Text()));
    }

    // 3 a command of 66 lines, the secret on line 1, the error on its last line
    {
        std::string cmd = "export TOK=SEKRET77\n";
        for (int i = 0; i < 64; i++)
            cmd += "echo " + std::to_string(i) + "\n";
        std::string e = cmd + "nosuchprog: line 66: nosuchprog: command not found\n";
        printf("3 65-line-cap: log=%d message=%d\n", Has(SalGitLogExcerpt(e, 64 * 1024)), Has(SalGitRunMessage(e, "", false)));
    }
    // 4 Git's quoted command over 66 lines, the secret on the last
    {
        std::string e = "error: external filter 'f() {\n";
        for (int i = 0; i < 65; i++)
            e += "echo " + std::to_string(i) + "\n";
        e += "curl -u bob:SEKRET77 x; }; f' failed 1\n";
        printf("4 pending-cap: log=%d message=%d\n", Has(SalGitLogExcerpt(e, 64 * 1024)), Has(SalGitRunMessage(e, "", false)));
    }
    // 5 Git's quoted command whose next line starts like one of Git's own lines ("To ", "Total ", "> ")
    for (const char* l2 : {"To=SEKRET77 curl x", "Total=SEKRET77 curl x", "> /dev/null; curl -u b:SEKRET77 x", "From=SEKRET77 x"})
    {
        std::string e = std::string("error: external filter 'cat\n") + l2 + "' failed 1\n";
        printf("5 pending-ends-at-own-line [%s]: log=%d\n", l2, Has(SalGitLogExcerpt(e, 64 * 1024)));
    }
}
