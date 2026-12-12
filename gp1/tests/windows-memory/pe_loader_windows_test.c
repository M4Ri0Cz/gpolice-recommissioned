#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "win32hle.h"
#include "pe_format.h"
#include "pe_loader.h"

ptrdiff_t g_mem_base;
void hle_fatal(const char *format, ...) { (void)format; abort(); }

static int failures;
static void check(const char *what, int ok) {
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); ++failures; }
}
static uint32_t resolve_import(const char *name) {
    return name && strcmp(name, "VirtualAlloc") == 0 ? 0x7f001234u : 0;
}
static uint32_t resolve_all_imports(const char *name) { return name && *name ? 0x7f001234u : 0; }

static void make_fixture(uint8_t file[0x600]) {
    memset(file, 0, 0x600);
    pe_dos_header *dos = (pe_dos_header *)file;
    dos->e_magic = 0x5a4d; dos->e_lfanew = 0x80;
    pe_nt_headers32 *nt = (pe_nt_headers32 *)(file + 0x80);
    nt->Signature = 0x4550; nt->FileHeader.Machine = 0x014c;
    nt->FileHeader.NumberOfSections = 2;
    nt->FileHeader.SizeOfOptionalHeader = sizeof(pe_opt_header32);
    pe_opt_header32 *o = &nt->OptionalHeader;
    o->Magic = 0x10b; o->AddressOfEntryPoint = 0x1000; o->ImageBase = 0x04000000;
    o->SectionAlignment = 0x1000; o->FileAlignment = 0x200;
    o->SizeOfImage = 0x3000; o->SizeOfHeaders = 0x200; o->NumberOfRvaAndSizes = 16;
    o->DataDirectory[PE_DIR_IMPORT] = (pe_data_dir){0x2080, 40};
    o->DataDirectory[PE_DIR_BASERELOC] = (pe_data_dir){0x2100, 12};
    pe_section_header *s = (pe_section_header *)((uint8_t *)&o[1]);
    s[0].Name[0] = '.'; s[0].Name[1] = 't'; s[0].VirtualSize = 0x300;
    s[0].VirtualAddress = 0x1000; s[0].SizeOfRawData = 0x200; s[0].PointerToRawData = 0x200;
    s[1].Name[0] = '.'; s[1].Name[1] = 'd'; s[1].VirtualSize = 0x400;
    s[1].VirtualAddress = 0x2000; s[1].SizeOfRawData = 0x200; s[1].PointerToRawData = 0x400;
    memset(file + 0x200, 0xa5, 0x200);
    *(uint32_t *)(file + 0x220) = 0x04001234;
    memcpy(file + 0x4b0, "KERNEL32.dll", 13);
    pe_import_descriptor *d = (pe_import_descriptor *)(file + 0x480);
    d[0].OriginalFirstThunk = 0x20c0; d[0].Name = 0x20b0; d[0].FirstThunk = 0x20d0;
    uint32_t *ilt = (uint32_t *)(file + 0x4c0); ilt[0] = 0x20e0;
    memcpy(file + 0x4e2, "VirtualAlloc", 13);
    pe_base_reloc *reloc = (pe_base_reloc *)(file + 0x500);
    reloc->VirtualAddress = 0x1000; reloc->SizeOfBlock = 12;
    uint16_t *entry = (uint16_t *)(reloc + 1); entry[0] = (PE_REL_HIGHLOW << 12) | 0x20; entry[1] = 0;
}
static int write_fixture(const uint8_t *file, size_t size) {
    FILE *f = fopen("phase1c-pe-fixture.bin", "wb");
    if (!f) return 0;
    int ok = fwrite(file, 1, size, f) == size;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

int main(int argc, char **argv) {
    hle_mem_init();
    uint8_t file[0x600]; make_fixture(file);
    check("synthetic PE fixture writes", write_fixture(file, sizeof file));
    pe_image img;
    check("actual PE loader maps a valid PE32 image", recomp_pe_map("phase1c-pe-fixture.bin", &img) == 0);
    if (img.base) {
        uint8_t *text = (uint8_t *)hle_ptr(img.base + 0x1000);
        check("file-backed section bytes copied", text[0x10] == 0xa5);
        check("section virtual tail is zero-filled BSS", text[0x250] == 0);
        check("loader retains guest ImageBase", img.base == 0x04000000u && img.entry == img.base + 0x1000u);
        check("import table resolves by name", recomp_pe_bind(&img, resolve_import) == 0 &&
              *(uint32_t *)hle_ptr(img.base + 0x20d0) == 0x7f001234u);
        hle_vm_release(img.base, img.span);
    } else check("valid image result has a mapped base", 0);

    make_fixture(file); file[0x80] = 0;
    check("invalid PE signature is rejected", write_fixture(file, sizeof file) &&
          recomp_pe_map("phase1c-pe-fixture.bin", &img) != 0 && img.base == 0);
    make_fixture(file);
    pe_section_header *sections = (pe_section_header *)(file + 0x80 + 4 + sizeof(pe_file_header) + sizeof(pe_opt_header32));
    sections[1].VirtualAddress = 0x1000;
    check("overlapping sections are rejected", write_fixture(file, sizeof file) &&
          recomp_pe_map("phase1c-pe-fixture.bin", &img) != 0 && img.base == 0);
    make_fixture(file); sections = (pe_section_header *)(file + 0x80 + 4 + sizeof(pe_file_header) + sizeof(pe_opt_header32));
    sections[0].PointerToRawData = 0xfffffe00u;
    check("out-of-file section offsets are rejected", write_fixture(file, sizeof file) &&
          recomp_pe_map("phase1c-pe-fixture.bin", &img) != 0 && img.base == 0);

    make_fixture(file);
    ((pe_import_descriptor *)(file + 0x480))->OriginalFirstThunk = 0x3000u;
    check("fixture writes malformed import case", write_fixture(file, sizeof file));
    check("malformed import thunk is rejected safely", recomp_pe_map("phase1c-pe-fixture.bin", &img) == 0 &&
          recomp_pe_bind(&img, resolve_import) == -1);
    if (img.base) hle_vm_release(img.base, img.span);

    make_fixture(file); check("fixture restored for relocation", write_fixture(file, sizeof file));
    check("loader maps at a nonpreferred guest base", recomp_pe_map_any("phase1c-pe-fixture.bin", &img) == 0 && img.base != img.image_base);
    if (img.base) {
        check("HIGHLOW relocation adjusts the mapped pointer", *(uint32_t *)hle_ptr(img.base + 0x1020) == img.base + 0x1234u);
        check("relocated image still binds imports", recomp_pe_bind(&img, resolve_import) == 0 &&
              *(uint32_t *)hle_ptr(img.base + 0x20d0) == 0x7f001234u);
        hle_vm_release(img.base, img.span);
    }
    if (argc > 1) {
        check("original OEM executable maps as PE32 data", recomp_pe_map(argv[1], &img) == 0);
        if (img.base) {
            check("OEM image remains at its preferred guest address", img.base == img.image_base);
            check("OEM import metadata walks within the mapped image", recomp_pe_bind(&img, resolve_all_imports) == 0);
            hle_vm_release(img.base, img.span);
        }
    }
    make_fixture(file);
    pe_base_reloc *bad_reloc = (pe_base_reloc *)(file + 0x500); bad_reloc->SizeOfBlock = 4;
    check("malformed relocation block is rejected", write_fixture(file, sizeof file) &&
          recomp_pe_map_any("phase1c-pe-fixture.bin", &img) != 0 && img.base == 0);
    uint32_t cleanup = hle_vm_reserve(0x10000000u, 0x3000u);
    check("failed relocation releases the guest range", cleanup == 0x10000000u);
    if (cleanup) hle_vm_release(cleanup, 0x3000u);
    make_fixture(file);
    ((pe_opt_header32 *)(file + 0x80 + 4 + sizeof(pe_file_header)))->DataDirectory[PE_DIR_BASERELOC] = (pe_data_dir){0, 0};
    check("image without relocations is rejected at a different base", write_fixture(file, sizeof file) &&
          recomp_pe_map_any("phase1c-pe-fixture.bin", &img) != 0 && img.base == 0);
    cleanup = hle_vm_reserve(0x10000000u, 0x3000u);
    check("missing-relocation failure releases the guest range", cleanup == 0x10000000u);
    if (cleanup) hle_vm_release(cleanup, 0x3000u);
    remove("phase1c-pe-fixture.bin");
    if (failures) return 1;
    puts("pe_loader_windows_test: all checks passed");
    return 0;
}
