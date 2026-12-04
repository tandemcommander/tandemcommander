r"""Tests of tools/check_webview_settings.py (feature 450).

Each test builds a small source tree in a temporary folder and runs the check on it with --root.
Run from the repository root:

    python -m unittest tools/test_check_webview_settings.py -v

Negative control: NEG_CHECK=<path of another version of the check> runs the same tests against
that script. The tree of main before feature 450 is the other negative control: the check run
with --root on a checkout of it fails G2 for webkeeper.cpp (recorded in the feature's fix-log).
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CHECK = os.environ.get("NEG_CHECK") or os.path.join(HERE, "check_webview_settings.py")

HOST = r'''// webhost.cpp
const wchar_t* TcWebBrowserArguments()
{
    return L"--disable-background-networking --disable-features=msWebOOUI,msPdfOOUI";
}
ComPtr<CoreWebView2EnvironmentOptions> TcWebBuildEnvOptions()
{
    auto options = Make<CoreWebView2EnvironmentOptions>();
    options->put_AdditionalBrowserArguments(TcWebBrowserArguments());
    options->put_IsCustomCrashReportingEnabled(TRUE);
    return options;
}
bool TcWebApplyDataFolderSettings(ICoreWebView2* webview)
{
    ComPtr<ICoreWebView2Settings8> st8;
    st8->put_IsReputationCheckingRequired(FALSE);
    return true;
}
static void ApplyControllerReady(CTcWebHostImpl* impl, ICoreWebView2Controller* ctl)
{
    TcWebApplyDataFolderSettings(impl->webview.Get());
}
void Create()
{
    env->CreateCoreWebView2Controller(hwnd, handler);
}
'''

KEEPER = r'''// webkeeper.cpp
void CTcWebKeeper::ControllerReady(void* controllerRaw)
{
    if (FAILED(ctl->get_CoreWebView2(&s->webview)) || !s->webview)
        return;
    TcWebApplyDataFolderSettings(s->webview.Get());
}
void CTcWebKeeper::Arm()
{
    env->CreateCoreWebView2Controller(s->hwnd, handler);
}
'''

KEEPER_WITHOUT_CALL = r'''// webkeeper.cpp (as before feature 450)
void CTcWebKeeper::ControllerReady(void* controllerRaw)
{
    ctl->put_IsVisible(FALSE);
}
void CTcWebKeeper::Arm()
{
    env->CreateCoreWebView2Controller(s->hwnd, handler);
}
'''

OPTS_H = r'''#pragma once
Microsoft::WRL::ComPtr<CoreWebView2EnvironmentOptions> TcWebBuildEnvOptions();
bool TcWebApplyDataFolderSettings(ICoreWebView2* webview);
'''


class CheckTest(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix="tc450_")
        self.write("src/common/webhost/webhost.cpp", HOST)
        self.write("src/common/webhost/webkeeper.cpp", KEEPER)
        self.write("src/common/webhost/webenvopts.h", OPTS_H)
        self.write("src/common/dep/webview2/include/WebView2.h",
                   "virtual HRESULT put_IsReputationCheckingRequired(BOOL v) = 0;\n"
                   "virtual HRESULT CreateCoreWebView2Controller(HWND h, void* c) = 0;\n")
        self.write("src/plugins/codeview/viewer.cpp", "int ViewFile() { return 0; }\n")

    def tearDown(self):
        shutil.rmtree(self.root, ignore_errors=True)

    def write(self, rel, text):
        path = os.path.join(self.root, *rel.split("/"))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8-sig", newline="\r\n") as f:
            f.write(text)

    def run_check(self, *args):
        cmd = [sys.executable, CHECK, "--root", self.root] + list(args)
        r = subprocess.run(cmd, capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr

    def assertPasses(self):
        rc, out = self.run_check()
        self.assertEqual(rc, 0, out)
        self.assertIn("OK", out)

    def assertFails(self, rule, where=None):
        rc, out = self.run_check()
        self.assertEqual(rc, 1, out)
        self.assertIn(rule + ":", out)
        if where:
            self.assertIn(where, out)

    def test_good_tree_passes(self):
        self.assertPasses()

    def test_keeper_without_the_call_fails(self):
        # the defect of GitHub #38: the keeper creates a controller and applies nothing
        self.write("src/common/webhost/webkeeper.cpp", KEEPER_WITHOUT_CALL)
        self.assertFails("G2", "webkeeper.cpp")

    def test_call_only_in_a_comment_fails(self):
        self.write("src/common/webhost/webkeeper.cpp",
                   KEEPER_WITHOUT_CALL + "// TcWebApplyDataFolderSettings(s->webview.Get());\n")
        self.assertFails("G2", "webkeeper.cpp")

    def test_declaration_is_not_a_call(self):
        self.write("src/common/webhost/webkeeper.cpp",
                   "bool TcWebApplyDataFolderSettings(ICoreWebView2* webview);\n" + KEEPER_WITHOUT_CALL)
        self.assertFails("G2", "webkeeper.cpp")

    def test_a_third_creator_without_the_call_fails(self):
        self.write("src/plugins/newview/host.cpp", "void Go() { env->CreateCoreWebView2Controller(h, cb); }\n")
        self.assertFails("G2", os.path.join("src", "plugins", "newview", "host.cpp"))

    def test_other_creation_calls_without_the_call_fail(self):
        # review 1 of 450: the word boundary missed ...WithOptions and the composition controller
        for call in ("CreateCoreWebView2ControllerWithOptions(h, o, cb)",
                     "CreateCoreWebView2CompositionController(h, cb)",
                     "CreateCoreWebView2CompositionControllerWithOptions(h, o, cb)"):
            with self.subTest(call=call):
                self.write("src/plugins/newview/host.cpp", "void Go() { env->%s; }\n" % call)
                self.assertFails("G2", os.path.join("src", "plugins", "newview", "host.cpp"))

    def test_environment_creation_is_not_a_controller(self):
        self.write("src/plugins/newview/env.cpp",
                   "void E() { CreateCoreWebView2EnvironmentWithOptions(0, 0, 0, cb); }\n")
        self.assertPasses()

    def test_a_third_creator_with_the_call_passes(self):
        self.write("src/plugins/newview/host.cpp",
                   "void Go() { env->CreateCoreWebView2Controller(h, cb); }\n"
                   "void Ready(ICoreWebView2* w) { TcWebApplyDataFolderSettings(w); }\n")
        self.assertPasses()

    def test_no_creator_at_all_fails(self):
        self.write("src/common/webhost/webhost.cpp", HOST.replace("CreateCoreWebView2Controller", "Create2"))
        self.write("src/common/webhost/webkeeper.cpp", KEEPER.replace("CreateCoreWebView2Controller", "Create2"))
        self.assertFails("G2", "no file creates")

    def test_a_second_reputation_write_fails(self):
        self.write("src/plugins/codeview/viewer.cpp",
                   "void X(ICoreWebView2Settings8* s) { s->put_IsReputationCheckingRequired(TRUE); }\n")
        self.assertFails("G1", "viewer.cpp")

    def test_reputation_write_outside_the_host_file_fails(self):
        self.write("src/common/webhost/webhost.cpp", HOST.replace("st8->put_IsReputationCheckingRequired(FALSE);", ""))
        self.write("src/common/webhost/webkeeper.cpp",
                   KEEPER + "void Y(ICoreWebView2Settings8* s) { s->put_IsReputationCheckingRequired(FALSE); }\n")
        self.assertFails("G1", "webkeeper.cpp")

    def test_no_reputation_write_fails(self):
        self.write("src/common/webhost/webhost.cpp", HOST.replace("st8->put_IsReputationCheckingRequired(FALSE);", ""))
        self.assertFails("G1", "nowhere")

    def test_mentions_in_comments_and_strings_do_not_count(self):
        self.write("src/plugins/codeview/viewer.cpp",
                   "// put_IsReputationCheckingRequired is set by the host\n"
                   "/* CreateCoreWebView2Controller\n   put_IsReputationCheckingRequired(TRUE) */\n"
                   "const char* s = \"put_IsReputationCheckingRequired CreateCoreWebView2Controller\";\n"
                   "const wchar_t* r = LR\"x(put_AdditionalBrowserArguments)x\";\n")
        self.assertPasses()

    def test_vendored_sdk_is_not_scanned(self):
        # setUp already places both names in src/common/dep - a good tree passes with them there
        self.assertPasses()

    def test_second_arguments_writer_fails(self):
        self.write("src/plugins/codeview/viewer.cpp",
                   "void Z(ICoreWebView2EnvironmentOptions* o) { o->put_AdditionalBrowserArguments(L\"--x\"); }\n")
        self.assertFails("G3", "put_AdditionalBrowserArguments")

    def test_second_crash_option_writer_fails(self):
        self.write("src/plugins/codeview/viewer.cpp",
                   "void Z(ICoreWebView2EnvironmentOptions3* o) { o->put_IsCustomCrashReportingEnabled(FALSE); }\n")
        self.assertFails("G3", "put_IsCustomCrashReportingEnabled")

    def test_arguments_literal_in_two_files_fails(self):
        self.write("src/plugins/codeview/viewer.cpp",
                   "static const wchar_t* a = L\"--disable-features=msWebOOUI\";\n")
        self.assertFails("G3", "disable-features=msWebOOUI")

    def test_help_and_bad_usage(self):
        r = subprocess.run([sys.executable, CHECK, "--help"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0)
        self.assertIn("TcWebApplyDataFolderSettings", r.stdout)
        r = subprocess.run([sys.executable, CHECK, "--bogus"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 2)


if __name__ == "__main__":
    unittest.main()
