/* FILE: native/gmb_db_c/src/ISAM/IsamPageChecksum.c */
/* Port 1:1 di modules/Database/ISAM/IsamPageChecksum.cs */
/* Ogni riga del C# è sotto come // — nessun commento, attributo o riga persa. */
#include "../../include/gmb_db_port.h"

/* --- C# originale --- */
//// FILE: Basic.ISAM.IsamPageChecksum
//namespace Basic.ISAM;
//
///// <summary>
///// CRC32 IEEE per pagine B+ da 4096 byte. I byte 4092–4095 contengono il checksum;
///// durante il calcolo quella regione è trattata come zero (stile SQLite page checksum).
///// </summary>
//internal static class IsamPageChecksum
//{
//    internal const int PageSize = 4096;
//    internal const int ChecksumOffset = PageSize - sizeof(uint);
//    private static readonly uint[] Crc32Table = CreateCrc32Table();
//
//    internal static void WriteChecksum(Span<byte> page)
//    {
//        if (page.Length < PageSize)
//        {
//            throw new ArgumentException($"Il buffer pagina deve essere almeno {PageSize} byte.", nameof(page));
//        }
//
//        page[ChecksumOffset] = 0;
//        page[ChecksumOffset + 1] = 0;
//        page[ChecksumOffset + 2] = 0;
//        page[ChecksumOffset + 3] = 0;
//
//        var crc = Compute(page[..PageSize]);
//        page[ChecksumOffset] = (byte)crc;
//        page[ChecksumOffset + 1] = (byte)(crc >> 8);
//        page[ChecksumOffset + 2] = (byte)(crc >> 16);
//        page[ChecksumOffset + 3] = (byte)(crc >> 24);
//    }
//
//    internal static bool TryValidate(ReadOnlySpan<byte> page, out uint storedChecksum)
//    {
//        storedChecksum = 0;
//        if (page.Length < PageSize)
//        {
//            return false;
//        }
//
//        storedChecksum = BitConverter.ToUInt32(page[ChecksumOffset..PageSize]);
//        if (storedChecksum == 0)
//        {
//            return true;
//        }
//
//        var copy = page[..PageSize].ToArray();
//        copy[ChecksumOffset] = 0;
//        copy[ChecksumOffset + 1] = 0;
//        copy[ChecksumOffset + 2] = 0;
//        copy[ChecksumOffset + 3] = 0;
//        return Compute(copy) == storedChecksum;
//    }
//
//    private static uint Compute(ReadOnlySpan<byte> data)
//    {
//        var crc = 0xFFFFFFFFu;
//        foreach (var b in data)
//        {
//            crc = Crc32Table[(crc ^ b) & 0xFF] ^ (crc >> 8);
//        }
//
//        return crc ^ 0xFFFFFFFFu;
//    }
//
//    private static uint[] CreateCrc32Table()
//    {
//        const uint polynomial = 0xEDB88320u;
//        var table = new uint[256];
//        for (uint i = 0; i < 256; i++)
//        {
//            var crc = i;
//            for (var j = 0; j < 8; j++)
//            {
//                crc = (crc & 1) != 0 ? polynomial ^ (crc >> 1) : crc >> 1;
//            }
//
//            table[i] = crc;
//        }
//
//        return table;
//    }
//}

/* --- C (corrispondenza funzione-per-funzione: riempito file per file) --- */

#include <unistd.h>
#include <pthread.h>
#include <string.h>

/* CRC32 IEEE (polinomio riflesso 0xEDB88320), SLICING-BY-4: quattro tabelle da 256
 * e 4 byte per iterazione. Il VALORE e' identico al CRC32 standard (stesso init
 * 0xFFFFFFFF e xor finale), quindi i file restano compatibili col motore C# e con
 * i file esistenti. Prima era byte-per-byte con una catena dipendente: su una
 * pagina da 4 KB costava ~2-4 us, ed e' il 30% del tempo di un insert (2 pagine
 * per riga). */
static uint32_t IsamPageChecksum_Tbl[4][256];
static pthread_once_t IsamPageChecksum_Once = PTHREAD_ONCE_INIT;

static void IsamPageChecksum_BuildTables(void)
{
    uint32_t i, j, c, k;
    for (i = 0; i < 256; i++) {
        c = i;
        for (j = 0; j < 8; j++)
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : (c >> 1);
        IsamPageChecksum_Tbl[0][i] = c;
    }
    for (k = 1; k < 4; k++)
        for (i = 0; i < 256; i++) {
            c = IsamPageChecksum_Tbl[k - 1][i];
            IsamPageChecksum_Tbl[k][i] = (c >> 8) ^ IsamPageChecksum_Tbl[0][c & 0xFF];
        }
    (void)IsamPageChecksum_Once; /* pthread_once garantisce una sola build */
}

/* aggiorna lo stato CRC con len byte (equivalente al CRC byte-per-byte) */
static uint32_t IsamPageChecksum_Update(uint32_t crc, const uint8_t* p, int len)
{
    while (len >= 4) {
        crc ^= (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
        crc = IsamPageChecksum_Tbl[3][crc & 0xFF] ^
              IsamPageChecksum_Tbl[2][(crc >> 8) & 0xFF] ^
              IsamPageChecksum_Tbl[1][(crc >> 16) & 0xFF] ^
              IsamPageChecksum_Tbl[0][(crc >> 24) & 0xFF];
        p += 4;
        len -= 4;
    }
    while (len-- > 0)
        crc = IsamPageChecksum_Tbl[0][(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return crc;
}

static uint32_t IsamPageChecksum_Compute(const uint8_t* data, int len)
{
    uint32_t crc = 0xFFFFFFFFu;
    pthread_once(&IsamPageChecksum_Once, IsamPageChecksum_BuildTables);
    crc = IsamPageChecksum_Update(crc, data, len);
    return crc ^ 0xFFFFFFFFu;
}

void IsamPageChecksum_WriteChecksum(uint8_t* page, int pageLen)
{
    uint32_t crc;
    if (pageLen < IsamPageChecksum_PageSize) return;
    page[IsamPageChecksum_ChecksumOffset] = 0;
    page[IsamPageChecksum_ChecksumOffset + 1] = 0;
    page[IsamPageChecksum_ChecksumOffset + 2] = 0;
    page[IsamPageChecksum_ChecksumOffset + 3] = 0;
    crc = IsamPageChecksum_Compute(page, IsamPageChecksum_PageSize);
    page[IsamPageChecksum_ChecksumOffset] = (uint8_t)crc;
    page[IsamPageChecksum_ChecksumOffset + 1] = (uint8_t)(crc >> 8);
    page[IsamPageChecksum_ChecksumOffset + 2] = (uint8_t)(crc >> 16);
    page[IsamPageChecksum_ChecksumOffset + 3] = (uint8_t)(crc >> 24);
}

/* Validazione SENZA copia dei 4 KB: il campo checksum (in coda alla pagina) è
 * trattato come zero aggiornando lo stato con 4 byte zero. Prima si copiava
 * l'intera pagina in uno stack buffer a OGNI load: un memcpy da 4 KB per pagina. */
int IsamPageChecksum_TryValidate(const uint8_t* page, int pageLen, uint32_t* storedChecksum)
{
    uint32_t crc;
    if (storedChecksum) *storedChecksum = 0;
    if (pageLen < IsamPageChecksum_PageSize) return 0;
    if (storedChecksum)
        *storedChecksum = (uint32_t)page[IsamPageChecksum_ChecksumOffset]
            | ((uint32_t)page[IsamPageChecksum_ChecksumOffset + 1] << 8)
            | ((uint32_t)page[IsamPageChecksum_ChecksumOffset + 2] << 16)
            | ((uint32_t)page[IsamPageChecksum_ChecksumOffset + 3] << 24);
    if (storedChecksum && *storedChecksum == 0) return 1; /* pagina senza checksum (legacy) */
    pthread_once(&IsamPageChecksum_Once, IsamPageChecksum_BuildTables);
    crc = 0xFFFFFFFFu;
    crc = IsamPageChecksum_Update(crc, page, IsamPageChecksum_ChecksumOffset);
    crc = IsamPageChecksum_Update(crc, (const uint8_t*)"\0\0\0\0", 4);
    crc = IsamPageChecksum_Update(crc, page + IsamPageChecksum_ChecksumOffset + 4,
                                  IsamPageChecksum_PageSize - IsamPageChecksum_ChecksumOffset - 4);
    crc ^= 0xFFFFFFFFu;
    if (!storedChecksum) return 0;
    return crc == *storedChecksum;
}
