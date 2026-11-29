#include <fs.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdbool.h>

//lê setor do disco
int disk_read_sector(FILE *fp, u32 sector, void *buffer) {
    //verificação do tipo de entreada
    if (!fp || !buffer) {
        return -1;
    }

    //posiciona o cursor no offset exato do setor
    //long pois u32 sector nao é assinado 
    //faz setor * 512
    if (fseek(fp, (long)sector * SECTOR_SIZE, SEEK_SET) != 0) {
        return -1;
    }

    //leitura do bloco de 512 bytes para o buffer
    if (fread(buffer, SECTOR_SIZE, 1, fp) != 1) {
        return -1;
    }

    return 0;
}

//escreve no setor do disco
int  disk_write_sector(FILE *fp, u32 sector, const void *buffer){

    //verificação do tipo de entrada
    if (!fp || !buffer) {
        return -1;
    }

    //posiciona o cursor no offset exato do setor
    //long pois u32 sector nao é assinado 
    //faz setor * 512
    if (fseek(fp, (long)sector * SECTOR_SIZE, SEEK_SET) != 0) {
        return -1;
    }

    //escrita do bloco de 512 bytes para o buffer
    if (fwrite(buffer, SECTOR_SIZE, 1, fp) != 1) {
        return -1;
    }

    //garante que os dados saiam do buffer da stdio
    if (fflush(fp) != 0) {
        return -1;
    }
    return 0;
};


//pega clusater do disco para setor
u32  disk_cluster_to_sector(const FS *fs, u16 cluster){

    //valida se clusters 0 e 1 são reservados
    //valida se não existe area de dados
    if (!fs || cluster < 2 || cluster > fs->total_clusters + 1) {
        return 0;
    }

    //calcula formula setor(c) = (33 + 2F) + (c − 2)
    //F é o tamanho de cada copia da FAT sem stores
    u32 first_data_sector = 33 + (2 * (u32)fs->boot.setores_por_fat);
    return first_data_sector + (cluster - 2);

};


int  disk_format(const char *path, u16 total_sectors){

    //verifica se està dentro do intervalo
    //verifica o path tbm
    if (!path || total_sectors < MIN_SECTORS || total_sectors > MAX_SECTORS) {
        fprintf(stderr, "Erro: total de setores deve estar entre %d e %d.\n",MIN_SECTORS, MAX_SECTORS);
        return -1;
    }

    //garante divisao retornar numero inteiro
    u16 F = (2 * (u32)total_sectors + SECTOR_SIZE - 1) / SECTOR_SIZE;
    u16 N = total_sectors - 33 - (2*F);

    long bytes_necessarios = (long)total_sectors * SECTOR_SIZE;

    struct stat st;
    FILE *fp = NULL;
    bool block_device = (stat(path, &st) == 0 && S_ISBLK(st.st_mode));
    if (block_device){

        //checagem de tamanho
        //checagem se arquivo existe
        fp = fopen(path, "r+b"); //leitura + escrita
        if (!fp) {
            perror("Erro ao abrir dispositivo");
            return -1;
        }

        //coloca no ultimo byte do arquivo e verifica se è diferente de 0
        if (fseek(fp, 0, SEEK_END) != 0) {
            fclose(fp);
            return -1;
        }

        //ftell() calcula tamanho do arquivo
        long tamanho_device = ftell(fp);
        if (tamanho_device < bytes_necessarios) {
            fprintf(stderr, "Erro: dispositivo menor que %ld bytes.\n", bytes_necessarios);
            fclose(fp);
            return -1;
        }
    }
    else{//arquivo de .img

        
        fp = fopen(path, "w+b");
        if (!fp) {
            perror("Erro ao criar imagem");
            return -1;
        }

        //zera os 512 bytes
        u8 zero_sector[SECTOR_SIZE] = {0};
        for (u32 s = 0; s < total_sectors; s++) {
            if (disk_write_sector(fp, s, zero_sector) != 0) {
                fclose(fp);
                return -1;
            }
        }
    }
    BootSector boot = {0}; //zera os 512 bytes
    //copia assinatura FS16 para boot.assinatura
    memcpy(boot.assinatura, "FS16", 4);
    boot.bytes_por_setor=SECTOR_SIZE;        
    boot.setores_por_cluster= SECTORS_PER_CLUSTER; 
    boot.copias_da_fat = FAT_COPIES;          
    boot.setores_reservados= RESERVED_SECTORS;
    boot.entradas_raiz= MAX_ROOT_ENTRIES;
    boot.total_setores= total_sectors;
    boot.setores_por_fat= F;

    if (disk_write_sector(fp, 0, &boot) != 0) {
        fprintf(stderr, "Erro ao gravar Boot Sector.\n");
        fclose(fp);
        return -1;
    }

    
    u16 fat_sector[SECTOR_SIZE / sizeof(u16)] = {0}; //256 entradas de 16 bits
    fat_sector[0] = FAT_MEDIA_TYPE; //tipo de midia com codigo: 0xFFF8
    fat_sector[1] = FAT_EOF; //fim de linha0xFFFF

    //verificaçâo para escrever fp tanto na FAT 1 quanto na FAT 2
    if (disk_write_sector(fp, 1, fat_sector) != 0 || disk_write_sector(fp, 1 + F, fat_sector) != 0) {
        fprintf(stderr, "Erro ao gravar início das FATs.\n");
        fclose(fp);
        return -1;
    }

    //zera outros setores das FAT
    memset(fat_sector, 0, SECTOR_SIZE);
    //faz a verificaçâo no for
    for (u16 i = 1; i < F; i++) {
        if (disk_write_sector(fp, 1 + i, fat_sector) != 0 || disk_write_sector(fp, 1 + F + i, fat_sector) != 0) {
            fprintf(stderr, "Erro ao zerar setores restantes das FATs.\n");
            fclose(fp);
            return -1;
        }
    }

    //passo 5: grava 32 setores zerados no diretório raiz (a partir de 1 + 2F)
    u8 zero_sector[SECTOR_SIZE] = {0};
    u32 root_start = 1 + (2 * (u32)F);
    for (u32 i = 0; i < ROOT_DIR_SECTOR; i++) {
        if (disk_write_sector(fp, root_start + i, zero_sector) != 0) {
            fprintf(stderr, "Erro ao zerar diretório raiz.\n");
            fclose(fp);
            return -1;
        }
    }

    // Passo 6: Resumo da formatação
    printf("Disco formatado com sucesso!\n");
    printf("Total de setores (T): %u\n", total_sectors);
    printf("Setores por FAT (F):  %u\n", F);
    printf("Clusters de dados (N): %u\n", N);
    printf("Espaço disponível:    %u bytes\n", (u32)N * SECTOR_SIZE);
    fclose(fp);
    return 0;
};


int  disk_open(const char *path, FS *fs){

    //confere buffer e caminho
    if (!path || !fs) {
        return -1;
    }

    //zera o struct de controle
    memset(fs, 0, sizeof(FS));

    //abrindo em modo leitura
    fs->fp = fopen(path, "r+b");
    if (!fs->fp) {
        perror("Erro ao abrir o disco");
        return -1;
    }

    //lendo setor 0
    if (disk_read_sector(fs->fp, 0, &fs->boot) != 0) {
        fprintf(stderr, "disco não formatado\n");
        disk_close(fs);
        return -1;
    }

    //confere f
    u16 F_esperado = (2 * (u32)fs->boot.total_setores + SECTOR_SIZE - 1) / SECTOR_SIZE;

    bool valid = (memcmp(fs->boot.assinatura, "FS16", 4) == 0) && (fs->boot.bytes_por_setor     == SECTOR_SIZE) && (fs->boot.setores_por_cluster == SECTORS_PER_CLUSTER) && (fs->boot.copias_da_fat       == FAT_COPIES) && (fs->boot.setores_reservados  == RESERVED_SECTORS) && (fs->boot.entradas_raiz       == MAX_ROOT_ENTRIES) && (fs->boot.total_setores       >= MIN_SECTORS) && (fs->boot.total_setores       <= MAX_SECTORS) && (fs->boot.setores_por_fat     == F_esperado);

    if (!valid) {
        fprintf(stderr, "disco não formatado\n");
        disk_close(fs);
        return -1;
    }

    // calcula (N = T - 33 - 2F)
    //total das cluster de dados
    fs->total_clusters = fs->boot.total_setores - 33 - (2 * fs->boot.setores_por_fat);

    //carrega a FAT e os diretorios raiz para a RAM
    if (fat_load(fs) != 0 || dir_load(fs) != 0) {
        fprintf(stderr, "Erro ao carregar FAT ou diretório raiz.\n");
        disk_close(fs);
        return -1;
    }

    return 0;

};
void disk_close(FS *fs){

    if (!fs) return;

    if (fs->fat) {
        free(fs->fat);
        fs->fat = NULL;
    }
    if (fs->fp) {
        fclose(fs->fp);
        fs->fp = NULL;
    }

};