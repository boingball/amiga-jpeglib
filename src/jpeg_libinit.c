#include "jpeg_library.h"

#ifdef __AMIGA__
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/libraries.h>
#include <exec/memory.h>
#include <exec/resident.h>
#include <clib/exec_protos.h>

struct JPEGLibraryBase {
    struct Library libNode;
    BPTR segList;
    struct ExecBase* sysBase;
};

extern APTR JPEGLibVectors[];

static struct JPEGLibraryBase* g_base;

struct Library* LibInit(struct JPEGLibraryBase* base, BPTR seglist, struct ExecBase* sysbase)
{
    base->segList = seglist;
    base->sysBase = sysbase;
    base->libNode.lib_Node.ln_Type = NT_LIBRARY;
    base->libNode.lib_Node.ln_Name = (char*)"jpeg.library";
    base->libNode.lib_Flags = LIBF_SUMUSED | LIBF_CHANGED;
    base->libNode.lib_Version = 1;
    base->libNode.lib_Revision = 0;
    g_base = base;
    return &base->libNode;
}

struct Library* LibOpen(void)
{
    g_base->libNode.lib_OpenCnt++;
    g_base->libNode.lib_Flags &= ~LIBF_DELEXP;
    return &g_base->libNode;
}

BPTR LibClose(void)
{
    if (g_base->libNode.lib_OpenCnt > 0) {
        g_base->libNode.lib_OpenCnt--;
    }

    if (g_base->libNode.lib_OpenCnt == 0 && (g_base->libNode.lib_Flags & LIBF_DELEXP)) {
        return LibExpunge();
    }

    return 0;
}

BPTR LibExpunge(void)
{
    BPTR seg;

    if (g_base->libNode.lib_OpenCnt != 0) {
        g_base->libNode.lib_Flags |= LIBF_DELEXP;
        return 0;
    }

    seg = g_base->segList;
    Remove((struct Node*)g_base);
    FreeMem((APTR)((ULONG)g_base - g_base->libNode.lib_NegSize), g_base->libNode.lib_NegSize + g_base->libNode.lib_PosSize);
    return seg;
}

ULONG LibReserved(void)
{
    return 0;
}

struct InitTable {
    APTR* funcs;
    APTR data;
    APTR init;
};

static const struct InitTable initTab = {
    JPEGLibVectors,
    0,
    (APTR)LibInit
};

const struct Resident ROMTag = {
    RTC_MATCHWORD,
    (struct Resident*)&ROMTag,
    (struct Resident*)(&ROMTag + 1),
    RTF_AUTOINIT,
    1,
    NT_LIBRARY,
    0,
    (char*)"jpeg.library",
    (char*)"jpeg.library 1.0",
    (APTR)&initTab
};

#endif
