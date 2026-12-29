// The report of a loaded module's header (game/system/loadedmodule.cpp [hypothesis]). Its texts are apart from those of
// cmemcard.cpp in the original, which makes it another source file.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through loadedmodule_exports.cpp. The
// names of the class and of the function are [hypothesis]. Written from the disassembly of both versions (identical code
// in US and PAL).
#include "decomp/gcsrc.h"
#include "loadedmodule.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void LoadedModule_Report(LoadedModule* self);

void OSReport(const char* format, ...);
}
#endif

// Prints the header of the loaded module, if there is one.
void LoadedModule_Report(PTR(LoadedModule) self)
{
    if (GC_FALLS_THROUGH(self->module != NULL)) {
        OSReport(GC_TEXT(loadedmodule_separator, "----------------------\n"));
        OSReport(GC_TEXT(loadedmodule_module_08x, "module=%08X\n"), self->module);
        OSReport(GC_TEXT(loadedmodule_bss_08x, "bss   =%08X\n"), self->bss);
        OSReport(GC_TEXT(loadedmodule_newline, "\n"));
        OSReport(GC_TEXT(loadedmodule_id_d, "id                %d\n"), self->module->id);
        OSReport(GC_TEXT(loadedmodule_numsections_d, "numSections       %d\n"), self->module->numSections);
        OSReport(GC_TEXT(loadedmodule_sectioninfooffset_08xh, "sectionInfoOffset %08xh\n"),
                 self->module->sectionInfoOffset);
        OSReport(GC_TEXT(loadedmodule_nameoffset_08xh, "nameOffset        %08xh\n"), self->module->nameOffset);
        OSReport(GC_TEXT(loadedmodule_namesize_d, "nameSize          %d\n"), self->module->nameSize);
        OSReport(GC_TEXT(loadedmodule_version_d, "version           %d\n"), self->module->version);
        OSReport(GC_TEXT(loadedmodule_newline, "\n"));
        OSReport(GC_TEXT(loadedmodule_bsssize_d, "bssSize           %d\n"), self->module->bssSize);
        OSReport(GC_TEXT(loadedmodule_reloffset_08xh, "relOffset         %08xh\n"), self->module->relOffset);
        OSReport(GC_TEXT(loadedmodule_impoffset_08xh, "impOffset         %08xh\n"), self->module->impOffset);
        OSReport(GC_TEXT(loadedmodule_impsize_08xh, "impSize           %08xh\n"), self->module->impSize);
        OSReport(GC_TEXT(loadedmodule_prolog_08xh, "prolog            %08xh\n"), self->module->prolog);
        OSReport(GC_TEXT(loadedmodule_epilog_08xh, "epilog            %08xh\n"), self->module->epilog);
        OSReport(GC_TEXT(loadedmodule_unresolved_08xh, "unresolved        %08xh\n"), self->module->unresolved);
        if (GC_FALLS_THROUGH(self->module->version >= 2)) {
            OSReport(GC_TEXT(loadedmodule_align_08xh, "align             %08xh\n"), self->module->align);
            OSReport(GC_TEXT(loadedmodule_bssalign_08xh, "bssAlign          %08xh\n"), self->module->bssAlign);
        }
        if (GC_FALLS_THROUGH(self->module->version >= 3))
            OSReport(GC_TEXT(loadedmodule_fixsize_08xh, "fixSize           %08xh\n"), self->module->fixSize);
        OSReport(GC_TEXT(loadedmodule_newline, "\n"));
    }
}
