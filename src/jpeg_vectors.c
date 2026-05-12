#include "jpeg_library.h"

#ifdef __AMIGA__
#include <exec/types.h>

extern struct Library* LibOpen(void);
extern BPTR LibClose(void);
extern BPTR LibExpunge(void);
extern ULONG LibReserved(void);

APTR JPEGLibVectors[] = {
    (APTR)LibOpen,
    (APTR)LibClose,
    (APTR)LibExpunge,
    (APTR)LibReserved,
    (APTR)JPEG_CreateContext,
    (APTR)JPEG_DestroyContext,
    (APTR)JPEG_WriteRow24,
    (APTR)JPEG_EncodeToFile,
    (APTR)-1
};
#endif
