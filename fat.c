#include <fs.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>

//quantidade de entradas de 16 bits que cabem em um setor (512 / 2 = 256)
#define FAT_ENTRIES_PER_SECTOR (SECTOR_SIZE / sizeof(u16))

//aloca a FAT na memoria com os valores iniciais
int  fat_init(FS *fs){

    //verifica parametro
    if (!fs) {
        return -1;
    }

    //se ja existir uma FAT na memoria, libera para nao vazar
    if (fs->fat) {
        free(fs->fat);
        fs->fat = NULL;
    }

    //total de entradas = F setores * 256 entradas por setor
    size_t total_entries = (size_t)fs->boot.setores_por_fat * FAT_ENTRIES_PER_SECTOR;

    //calloc ja deixa tudo zerado (0x0000 = cluster livre)
    fs->fat = calloc(total_entries, sizeof(u16));
    if (!fs->fat) {
        perror("Erro ao alocar a FAT");
        return -1;
    }

    //as duas primeiras entradas sao reservadas
    fs->fat[0] = FAT_MEDIA_TYPE; //0xFFF8
    fs->fat[1] = FAT_EOF;        //0xFFFF

    return 0;
};

//le a FAT1 do disco para a memoria
int  fat_load(FS *fs){

    //verifica parametros
    if (!fs || !fs->fp) {
        return -1;
    }

    //aloca o vetor (tambem coloca os valores iniciais)
    if (fat_init(fs) != 0) {
        return -1;
    }

    //trata o vetor como bytes para poder ler setor por setor
    u8 *raw_bytes = (u8 *)fs->fat;

    //a FAT1 comeca no setor 1 e ocupa F setores
    for (u32 i = 0; i < fs->boot.setores_por_fat; i++) {
        if (disk_read_sector(fs->fp, 1 + i, raw_bytes + (i * SECTOR_SIZE)) != 0) {
            fprintf(stderr, "Erro ao ler a FAT1 (setor %u).\n", 1 + i);
            return -1;
        }
    }

    return 0;
};

//grava a FAT da memoria na FAT1 e na FAT2
int  fat_flush(const FS *fs){

    //verifica parametros
    if (!fs || !fs->fp || !fs->fat) {
        return -1;
    }

    u32 F = fs->boot.setores_por_fat;
    const u8 *raw_bytes = (const u8 *)fs->fat;

    //grava primeiro a FAT1 (comeca no setor 1)
    for (u32 i = 0; i < F; i++) {
        if (disk_write_sector(fs->fp, 1 + i, raw_bytes + (i * SECTOR_SIZE)) != 0) {
            fprintf(stderr, "Erro ao gravar a FAT1 (setor %u).\n", 1 + i);
            return -1;
        }
    }

    //depois grava a FAT2, copia identica (comeca no setor 1 + F)
    for (u32 i = 0; i < F; i++) {
        if (disk_write_sector(fs->fp, 1 + F + i, raw_bytes + (i * SECTOR_SIZE)) != 0) {
            fprintf(stderr, "Erro ao gravar a FAT2 (setor %u).\n", 1 + F + i);
            return -1;
        }
    }

    return 0;
};

//procura o primeiro cluster livre, retorna 0 se nao tiver nenhum
u16  fat_find_free(const FS *fs){

    //verifica parametros
    if (!fs || !fs->fat) {
        return 0;
    }

    //clusters de dados vao de 2 ate N + 1
    //u32 para nao estourar quando N + 1 = 65535 (limite do u16)
    for (u32 c = 2; c <= (u32)fs->total_clusters + 1; c++) {

        //so vale 0x0000, entao 0xFFF7 (defeituoso) e ignorado
        if (fs->fat[c] == FAT_FREE) {
            return (u16)c;
        }
    }

    //disco cheio
    return 0;
};

//conta quantos clusters estao livres
u32  fat_count_free(const FS *fs){

    //verifica parametros
    if (!fs || !fs->fat) {
        return 0;
    }

    u32 livres = 0;

    //percorre somente a area de dados (2 ate N + 1)
    for (u32 c = 2; c <= (u32)fs->total_clusters + 1; c++) {
        if (fs->fat[c] == FAT_FREE) {
            livres++;
        }
    }

    return livres;
}

//libera toda a cadeia de clusters de um arquivo (so na memoria)
//quem chamar precisa chamar fat_flush depois
void fat_free_chain(FS *fs, u16 start_cluster){

    //verifica parametros
    if (!fs || !fs->fat) {
        return;
    }

    //arquivo vazio nao tem cluster, entao nao tem o que liberar
    if (start_cluster == 0) {
        return;
    }

    u16 atual = start_cluster;

    //segue a cadeia ate encontrar o fim (0xFFFF)
    //tambem para se o cluster estiver fora da area de dados
    while (atual >= 2 && atual <= fs->total_clusters + 1) {

        //guarda o proximo antes de zerar a entrada atual
        u16 proximo = fs->fat[atual];

        //marca o cluster como livre
        fs->fat[atual] = FAT_FREE;

        //chegou no fim da cadeia
        if (proximo == FAT_EOF) {
            break;
        }

        atual = proximo;
    }
};
