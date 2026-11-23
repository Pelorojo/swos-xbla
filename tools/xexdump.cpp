// Dump decrypted+decompressed XEX2 basefile as a PE image (memory layout).
#include <file.h>
#include <image.h>
#include <xex.h>
#include <cstdio>
#include <cstring>
int main(int argc, char** argv) {
    if (argc < 3) { printf("usage: xexdump in.xex out.pe\n"); return 1; }
    auto file = LoadFile(argv[1]);
    if (file.empty()) { printf("load failed\n"); return 1; }
    Image img = Image::ParseImage(file.data(), file.size());
    if (!img.data) { printf("parse failed\n"); return 1; }
    printf("base=%zx size=%x entry=%zx sections=%zu\n", img.base, img.size, img.entry_point, img.sections.size());
    for (auto& s : img.sections) printf("  %-8s %zx %x flags=%x\n", s.name.c_str(), s.base, s.size, s.flags);
    FILE* f = fopen(argv[2], "wb"); fwrite(img.data.get(), 1, img.size, f); fclose(f);
    if (argc > 3) { FILE* g = fopen(argv[3], "w");
        for (auto& sym : img.symbols) fprintf(g, "%08zX %zu %s\n", sym.address, sym.size, sym.name.c_str());
        fclose(g); }
    return 0;
}
