// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// uifont570_tests.inc - feature 570 (Segoe UI and the text size of Windows): saltests of src/common/saluitext.h and of
// the parts of saluifont.h that need no window. Included by saltests.cpp.

// a template with 'items' controls; 'ex' = DLGTEMPLATEEX
static std::vector<WORD> MakeTemplate570(bool ex, const wchar_t* face, int points, int items, const wchar_t* title = L"T", DWORD style = DS_SETFONT)
{
    std::vector<WORD> t;
    auto dw = [&t](DWORD v) { t.push_back(LOWORD(v)); t.push_back(HIWORD(v)); };
    auto text = [&t](const wchar_t* s) { do t.push_back((WORD)*s); while (*s++ != 0); };
    if (ex)
    {
        t.push_back(1), t.push_back(0xFFFF);
        dw(7), dw(0x100), dw(style);
    }
    else
        dw(style), dw(0x100);
    t.push_back((WORD)items);
    t.push_back(1), t.push_back(2), t.push_back(200), t.push_back((WORD)-5);
    t.push_back(0xFFFF), t.push_back(33); // menu by number
    text(L"cls");
    text(title);
    if (style & DS_SETFONT)
    {
        t.push_back((WORD)points);
        if (ex)
            t.push_back(400), t.push_back(0x100);
        text(face);
    }
    for (int i = 0; i < items; i++)
    {
        if (t.size() % 2)
            t.push_back(0);
        for (int j = 0; j < (ex ? 12 : 9); j++)
            t.push_back((WORD)(1000 + 100 * i + j));
        t.push_back(0xFFFF), t.push_back(0x82);
        text(i % 2 ? L"odd" : L"even");
        t.push_back(0);
    }
    return t;
}

static void TestUiFont570()
{
    // the maximum: 150 % of 12 pixels, in every scaling; what Windows reports at 225 % ends at its own 150 %
    static const struct { int Dpi, At100, At125, At150, At225; } win[] = {{96, 12, 15, 18, 27}, {120, 15, 19, 23, 34}, {144, 18, 23, 27, 41}, {192, 24, 30, 36, 54}}; // measured, research R1
    for (const auto& w : win)
    {
        CHECK(SalUiLimitHeight(-w.At100, w.Dpi) == -w.At100 && SalUiLimitHeight(-w.At125, w.Dpi) == -w.At125);
        CHECK(SalUiLimitHeight(-w.At150, w.Dpi) == -w.At150 && SalUiLimitHeight(-w.At225, w.Dpi) == -w.At150);
        CHECK(SalUiDialogPointsOf(-w.At100, w.Dpi) == 9 && SalUiDialogPointsOf(-w.At125, w.Dpi) == 11);
        CHECK(SalUiDialogPointsOf(-w.At150, w.Dpi) == 13 && SalUiDialogPointsOf(-w.At225, w.Dpi) == 13);
    }
    CHECK(SalUiLimitHeight(0, 96) == 0 && SalUiLimitHeight(16, 96) == 16 && SalUiLimitHeight(40, 96) == 24);
    CHECK(SalUiLimitHeight(-30, 0) == -18 && SalUiLimitHeight(-30, -1) == -18);
    CHECK(SalUiDialogPointsOf(-8, 96) == 9 && SalUiDialogPointsOf(0, 96) == 9 && SalUiDialogPointsOf(16, 96) == 9); // never smaller than normal
    CHECK(SalUiDialogPointsOf(-13, 96) == 10);
    for (int dpi = 96; dpi <= 480; dpi += 24) // never above the maximum, never shrinking with a larger setting
    {
        int last = 0;
        for (int h = 1; h < 200; h++)
        {
            int limited = -SalUiLimitHeight(-h, dpi), points = SalUiDialogPointsOf(-h, dpi);
            CHECK(limited <= SalUiScale(18, dpi, 96) && points >= last && points >= 9 && points <= 13);
            CHECK(SalUiPointsToPixels(points, dpi) <= SalUiScale(18, dpi, 96));
            last = points;
        }
    }
    CHECK(SalUiPointsToPixels(9, 96) == 12 && SalUiPointsToPixels(13, 96) == 17 && SalUiPointsToPixels(8, 144) == 16);

    CHECK(SalUiNextPoints(13, 96) == 12 && SalUiNextPoints(9, 96) == 7 && SalUiNextPoints(9, 120) == 7 && SalUiNextPoints(9, 144) == 8 && SalUiNextPoints(8, 288) == 7);

    // templates, both kinds
    for (int kind = 0; kind < 2; kind++)
    {
        std::vector<WORD> t = MakeTemplate570(kind == 1, L"Segoe UI", 9, 3);
        CSalUiTemplateInfo info;
        CHECK(SalUiReadTemplate(t.data(), t.size() * 2, &info));
        CHECK(info.Style == DS_SETFONT && info.ExStyle == 0x100 && info.Cx == 200 && info.Cy == -5 && info.Items == 3);
        CHECK(info.PointsPos != 0 && t[info.PointsPos] == 9 && info.FaceLen == 8 && SalUiTemplateIsOurs(t.data(), &info));
        CHECK(SalUiTemplateBytes(t.data(), t.size() * 2) == t.size() * 2);
        for (size_t cut = 0; cut < t.size(); cut++) // a damaged one is refused, never read beyond its end
        {
            std::vector<WORD> part(t.begin(), t.begin() + cut);
            CHECK(SalUiTemplateBytes(part.data(), part.size() * 2) == 0);
        }
        std::vector<WORD> none = MakeTemplate570(kind == 1, L"", 0, 1, L"T", 0);
        CHECK(SalUiReadTemplate(none.data(), none.size() * 2, &info) && info.PointsPos == 0 && !SalUiTemplateIsOurs(none.data(), &info));
        CHECK(!SalUiTemplateSetFont(none.data(), none.size() * 2, 11));

        // the frame of a property sheet: another font, the controls stay what they were, wherever they are aligned
        static const wchar_t* const faces[] = {L"MS Shell Dlg", L"MS Shell Dlg 2", L"Tahoma 12", L"Segoe UI"};
        for (const wchar_t* face : faces)
            for (const wchar_t* title : {L"", L"a", L"ab"})
                for (int items = 0; items < 4; items++)
                {
                    std::vector<WORD> from = MakeTemplate570(kind == 1, face, 8, items, title), want = MakeTemplate570(kind == 1, L"Segoe UI", 13, items, title);
                    CHECK(SalUiTemplateSetFont(from.data(), from.size() * 2, 13));
                    CHECK(from.size() >= want.size() && memcmp(from.data(), want.data(), want.size() * 2) == 0);
                }
        std::vector<WORD> shorter = MakeTemplate570(kind == 1, L"Arial", 8, 2), same = shorter;
        CHECK(!SalUiTemplateSetFont(shorter.data(), shorter.size() * 2, 13) && shorter == same); // no room: untouched
        CHECK(SalUiReadTemplate(shorter.data(), shorter.size() * 2, &info) && !SalUiTemplateIsOurs(shorter.data(), &info));
    }
    CSalUiTemplateInfo info;
    CHECK(!SalUiReadTemplate(NULL, 100, &info) && !SalUiReadTemplate("", 0, &info));

    // the running part: the present Windows
    NONCLIENTMETRICSW ncm;
    CHECK(SalUiGetNonClientMetricsW(&ncm, 96) && ncm.lfMessageFont.lfHeight != 0 && SalUiLimitHeight(ncm.lfMenuFont.lfHeight, 96) == ncm.lfMenuFont.lfHeight);
    SIZE small = SalUiBaseUnits(9, 96), large = SalUiBaseUnits(13, 96);
    CHECK(small.cx == 7 && small.cy == 15 && large.cx == 9 && large.cy == 23);
    int wanted = SalUiDialogPoints(SalUiDpi(NULL));
    CHECK(SalUiFitPoints(NULL, 10, 10, WS_CAPTION, 0) == wanted && SalUiFitPoints(NULL, 30000, 10, WS_CAPTION, 0) == SAL_UI_POINTS_MIN);
    CHECK(SalUiFallbackFont(96) != NULL && SalUiFallbackFont(96) == SalUiFallbackFont(96) && SalUiFallbackFont(192) != SalUiFallbackFont(96));
}
