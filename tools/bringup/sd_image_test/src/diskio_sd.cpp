// FatFs disk layer on top of sd_card. Read only. The card is initialised by the
// diagnostics sequence first; FatFs only checks that it is ready.
#include "ff.h"
#include "diskio.h"
#include "sd_card.h"

extern "C" {

DSTATUS disk_status(BYTE pdrv) { return (pdrv == 0 && sdIsReady()) ? 0 : STA_NOINIT; }
DSTATUS disk_initialize(BYTE pdrv) { return disk_status(pdrv); }

DRESULT disk_read(BYTE pdrv, BYTE* buff, DWORD sector, UINT count) {
  if (pdrv != 0 || !sdIsReady()) return RES_NOTRDY;
  return sdReadBlocks(sector, buff, count) ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void* buff) {
  if (pdrv != 0 || !sdIsReady()) return RES_NOTRDY;
  switch (cmd) {
    case CTRL_SYNC: return RES_OK;
    case GET_SECTOR_COUNT: *(DWORD*)buff = sdSectorCount(); return RES_OK;
    case GET_SECTOR_SIZE: *(WORD*)buff = 512; return RES_OK;
    case GET_BLOCK_SIZE: *(DWORD*)buff = 1; return RES_OK;
    default: return RES_PARERR;
  }
}

}  // extern "C"
