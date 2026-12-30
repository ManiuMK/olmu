#include <windows.h>
#include <cstdio>
#include <vector>
int main() {
    printf("strona kodowa systemu %u\n", GetACP());
    for (const char* f : {"barlow.ttf", "stara.ttf", "nowa.ttf", "v1_stara_nazwy.ttf", "v2_nazwy.ttf", "v3_maxp.ttf", "v4_head.ttf", "v5_wszystko.ttf", "v6_barlow.ttf"}) {
        FILE* o = fopen(f, "rb"); std::vector<char> b(1 << 20); DWORD n = (DWORD)fread(b.data(), 1, b.size(), o), c = 0; fclose(o);
        HANDLE h = AddFontMemResourceEx(b.data(), n, nullptr, &c); printf("%s: wczytana=%d czcionek=%lu\n", f, h != nullptr, c);
        HDC dc = CreateCompatibleDC(nullptr);
        for (int cs : {DEFAULT_CHARSET, ANSI_CHARSET, EASTEUROPE_CHARSET}) {
            HFONT fo = CreateFontW(-20, 0, 0, 0, FW_NORMAL, 0, 0, 0, cs, 0, 0, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"LMU Marki"); SelectObject(dc, fo);
            wchar_t face[64]; GetTextFaceW(dc, 64, face); WORD g = 0; const wchar_t w = 0xE001; GetGlyphIndicesW(dc, &w, 1, &g, GGI_MARK_NONEXISTING_GLYPHS); SIZE s; GetTextExtentPoint32W(dc, &w, 1, &s);
            printf("  zestaw %3d: czcionka [%ls] znak %u szerokosc %ld\n", cs, face, g, s.cx);
        }
        if (h) RemoveFontMemResourceEx(h);
    }
}
