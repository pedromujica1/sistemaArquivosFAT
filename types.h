#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>

#define SECTOR_SIZE       512
#define MAX_ROOT_ENTRIES  512
#define ROOT_DIR_SECTORS  32
#define MIN_SECTORS       64
#define MAX_SECTORS       65535

#pragma pack(push, 1)

// Exatamente 512 bytes (Setor 0)
typedef struct {
    char     assinatura[4];        // Offset 0: "FS16"
    uint16_t bytes_por_setor;      // Offset 4: 512
    uint8_t  setores_por_cluster;  // Offset 6: 1
    uint8_t  copias_da_fat;        // Offset 7: 2
    uint16_t setores_reservados;   // Offset 8: 1
    uint16_t entradas_raiz;        // Offset 10: 512
    uint16_t total_setores;        // Offset 12: T (64 a 65535)
    uint16_t setores_por_fat;      // Offset 14: F = ceil(2*T / 512)
    uint8_t  reservado[496];       // Offset 16..511: preenchido com zeros
} BootSector;

// Exatamente 32 bytes (512 entradas = 16.384 bytes = 32 setores)
typedef struct {
    char     nome[11];             // Offset 0: 8 base + 3 ext (sem ponto)
    uint8_t  atributos;            // Offset 11: 0x20 para arquivo
    uint8_t  ignorar[14];          // Offset 12..25: zerado
    uint16_t cluster;              // Offset 26: primeiro cluster (0 se vazio)
    uint32_t tamanho;              // Offset 28: tamanho em bytes
} DirEntry;

#pragma pack(pop)

// Trava de segurança em tempo de compilação:
_Static_assert(sizeof(BootSector) == 512, "BootSector deve ter exatamente 512 bytes");
_Static_assert(sizeof(DirEntry) == 32, "DirEntry deve ter exatamente 32 bytes");

#endif