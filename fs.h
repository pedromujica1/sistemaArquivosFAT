#ifndef TYPES_H
#define TYPES_H

#include <assert.h> 
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <sys/stat.h>


typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef unsigned int uint;

#define PACKED __attribute__((__packed__))

//parâmetros fixos do sistema de arquivos
#define SECTOR_SIZE 512
#define SECTORS_PER_CLUSTER 1
#define RESERVED_SECTORS 1
#define FAT_COPIES 2
#define MAX_ROOT_ENTRIES 512
#define ROOT_DIR_SECTOR 32
#define MIN_SECTORS 64
#define MAX_SECTORS 65535

//valores fixos da FAT
#define FAT_FREE 0x0000
#define FAT_BAD 0xFFF7
#define FAT_MEDIA_TYPE 0xFFF8
#define FAT_EOF 0xFFFF

//valores fixos dos diretórios
#define DIR_FREE_END 0x00
#define DIR_DELETED 0xE5
#define ATTR_READ_ONLY 0x01
#define ATTR_HIDDEN 0x02
#define ATTR_SYSTEM 0x04
#define ATTR_VOLUME_ID 0x08
#define ATTR_DIRECTORY 0x10
#define ATTR_ARCHIVE 0x20

//setor 0
typedef struct PACKED BootSector {
    char assinatura[4];       //offset 0: "FS16"
    u16 bytes_por_setor;     //offset 4: 512
    u8 setores_por_cluster; //offset 6: 1
    u8 copias_da_fat;       //offset 7: 2
    u16 setores_reservados;  //offset 8: 1
    u16 entradas_raiz;       //offset 10: 512
    u16 total_setores;       //offset 12: T (64 a 65535)
    u16 setores_por_fat;     //offset 14: F = (2*T / 512)
    u8 reservado[496];      //offset 16..511: preenchido com zeros
} BootSector;

// Entrada de diretório
typedef struct PACKED DirEntry {
    char nome[11];    //offset 0: 8 base + 3 ext (sem ponto)
    u8   atributos;   //offset 11: 0x20 para arquivo
    u8   ignorar[14]; //offset 12..25: zerado
    u16  cluster;     //offset 26: primeiro cluster (0 se vazio)
    u32  tamanho;     //offset 28: tamanho em bytes
} DirEntry;

//asserts para validar tamanho do bootSector e dirEntry
static_assert(sizeof(BootSector) == 512, "BootSector deve ter exatamente 512 bytes");
static_assert(sizeof(DirEntry) == ROOT_DIR_SECTOR, "DirEntry deve ter exatamente 32 bytes");

typedef struct {
    FILE *fp;
    BootSector  boot;
    u16 total_clusters;
    u16*fat;
    DirEntry root[MAX_ROOT_ENTRIES];
} FS;

/* --- disk.c (Pedro Miotto) --- */
int  disk_read_sector(FILE *fp, u32 sector, void *buffer);
int  disk_write_sector(FILE *fp, u32 sector, const void *buffer);
u32  disk_cluster_to_sector(const FS *fs, u16 cluster);
int  disk_format(const char *path, u16 total_sectors);
int  disk_open(const char *path, FS *fs);
void disk_close(FS *fs);

/* --- fat.c (Gabriel Costa) --- */
int  fat_init(FS *fs);
int  fat_load(FS *fs);
int  fat_flush(const FS *fs);
u16  fat_find_free(const FS *fs);
u32  fat_count_free(const FS *fs);
void fat_free_chain(FS *fs, u16 start_cluster);

/* --- dir.c (Pedro Michalski) --- */
int  to_8_3(const char *input, char out[11]);
int  dir_init(FS *fs);
int  dir_load(FS *fs);
int  dir_flush(const FS *fs);
int  dir_find_entry(const FS *fs, const char name_8_3[11]);
int  dir_find_free(const FS *fs);
int  fs_copy_in(FS *fs, const char *src_path, const char *dest_name);
int  fs_copy_out(FS *fs, const char *src_name, const char *dest_path);
void fs_list(const FS *fs);
int  fs_remove(FS *fs, const char *name);

#endif