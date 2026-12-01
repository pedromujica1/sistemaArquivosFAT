#include <fs.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdbool.h>

static bool is_valid_8_3_char(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

int to_8_3(const char *input, char out[11]) {
    //verifica parametros
    if (!input || !out || input[0] == '\0') {
        return -1;
    }

    //pega o ultimo .
    const char *last_dot = strrchr(input, '.');
    
    //guarda base e extensao
    size_t base_len = 0;
    size_t ext_len  = 0;
    const char *ext_start = NULL;

    //se ultimo . for diferente de NULO
    if (last_dot != NULL) {
        //pega a posicao da base
        base_len  = (size_t)(last_dot - input);
        //extensao = ultimo . + 1
        ext_start = last_dot + 1;
        ext_len   = strlen(ext_start);
    } else {
        //caso nome nao tenha ponto
        //a base é somente o tamanho do input
        base_len = strlen(input);
    }

    //validação de tamanhos
    if (base_len < 1 || base_len > 8 || ext_len > 3) {
        return -1;
    }

    //preenche os 11 bytes de saida com ' '
    memset(out, ' ', 11);

    //converte a base para maiúsculas (posições 0..7)
    for (size_t i = 0; i < base_len; i++) {
        unsigned char c = (unsigned char)toupper((unsigned char)input[i]);
        if (!is_valid_8_3_char(c)) {
            return -1;
        }
        out[i] = (char)c;
    }

    //converte a extensão para maiúsculas (posições 8..10)
    for (size_t i = 0; i < ext_len; i++) {
        unsigned char c = (unsigned char)toupper((unsigned char)ext_start[i]);
        if (!is_valid_8_3_char(c)) {
            return -1;
        }
        out[8 + i] = (char)c;
    }

    return 0;
}

int dir_init(FS *fs) {
    //verifica param
    if (!fs) {
        return -1;
    }

    //zera as 512 entradas em memória 
    //(primeiro byte 0x00 = livre e fim do diretório)
    memset(fs->root, 0, sizeof(fs->root));

    //grava os 32 setores zerados no disco a partir de 1 + 2F
    return dir_flush(fs);
}

int dir_flush(const FS *fs) {
    //verifica params
    if (!fs || !fs->fp) {
        return -1;
    }

    //inicio do diretorio root
    u32 root_start = 1 + (2 * (u32)fs->boot.setores_por_fat);
    const u8 *raw_bytes = (const u8 *)fs->root;

    //512 entradas * 32 bytes = 16.384 bytes = 32 setores de 512 bytes
    for (u32 i = 0; i < ROOT_DIR_SECTOR; i++) {
        if (disk_write_sector(fs->fp, root_start + i, raw_bytes + (i * SECTOR_SIZE)) != 0) {
            return -1;
        }
    }

    return 0;
}

int dir_load(FS *fs) {
    if (!fs || !fs->fp) {
        return -1;
    }

    u32 root_start = 1 + (2 * (u32)fs->boot.setores_por_fat);
    u8 *raw_bytes = (u8 *)fs->root;

    for (u32 i = 0; i < ROOT_DIR_SECTOR; i++) {
        if (disk_read_sector(fs->fp, root_start + i, raw_bytes + (i * SECTOR_SIZE)) != 0) {
            return -1;
        }
    }

    return 0;
}


//procura uma entrada pelo nome 8.3 (compara os 11 bytes)
//retorna o indice da entrada ou -1 se nao existir
int dir_find_entry(const FS *fs, const char name_8_3[11]) {
    if (!fs || !name_8_3) {
        return -1;
    }

    for (int i = 0; i < MAX_ROOT_ENTRIES; i++) {
        u8 primeiro = (u8)fs->root[i].nome[0];

        //0x00 = livre e fim do diretorio, nao tem mais nada depois
        if (primeiro == DIR_FREE_END) {
            break;
        }

        //0xE5 = entrada apagada, ignora
        if (primeiro == DIR_DELETED) {
            continue;
        }

        if (memcmp(fs->root[i].nome, name_8_3, 11) == 0) {
            return i;
        }
    }

    return -1;
}

//primeira posicao livre (0x00 ou 0xE5), -1 se o diretorio estiver cheio
int dir_find_free(const FS *fs) {
    if (!fs) {
        return -1;
    }

    for (int i = 0; i < MAX_ROOT_ENTRIES; i++) {
        u8 primeiro = (u8)fs->root[i].nome[0];
        if (primeiro == DIR_FREE_END || primeiro == DIR_DELETED) {
            return i;
        }
    }

    return -1;
}

//copia um arquivo do HD para o sistema de arquivos
//ordem de escrita: dados -> FAT1/FAT2 -> diretorio
int fs_copy_in(FS *fs, const char *src_path, const char *dest_name) {
    if (!fs || !fs->fp || !fs->fat || !src_path) {
        return -1;
    }

    //sem nome de destino, usa o nome base do arquivo de origem
    if (!dest_name) {
        const char *barra = strrchr(src_path, '/');
        dest_name = barra ? barra + 1 : src_path;
    }

    //passo 2: converte o nome e confere duplicado e entrada livre
    char nome[11];
    if (to_8_3(dest_name, nome) != 0) {
        fprintf(stderr, "Erro: nome '%s' invalido para o formato 8.3.\n", dest_name);
        return -1;
    }

    if (dir_find_entry(fs, nome) >= 0) {
        fprintf(stderr, "Erro: o arquivo '%s' ja existe no sistema de arquivos.\n", dest_name);
        return -1;
    }

    int slot = dir_find_free(fs);
    if (slot < 0) {
        fprintf(stderr, "Erro: diretorio raiz cheio (%d arquivos).\n", MAX_ROOT_ENTRIES);
        return -1;
    }

    //passo 1: confere se a origem e um arquivo comum, abre e descobre o tamanho S
    struct stat st;
    if (stat(src_path, &st) != 0) {
        perror("Erro ao acessar o arquivo de origem");
        return -1;
    }
    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "Erro: '%s' nao e um arquivo regular.\n", src_path);
        return -1;
    }

    FILE *src = fopen(src_path, "rb");
    if (!src) {
        perror("Erro ao abrir o arquivo de origem");
        return -1;
    }

    if (fseek(src, 0, SEEK_END) != 0) {
        fclose(src);
        return -1;
    }
    long tam = ftell(src);
    if (tam < 0 || fseek(src, 0, SEEK_SET) != 0) {
        fclose(src);
        return -1;
    }

    //passo 3: clusters necessarios = ceil(S / 512), confere antes de gravar
    //calcula em uint64_t para evitar overflow caso o arquivo seja muito grande
    uint64_t necessarios64 = ((uint64_t)tam + SECTOR_SIZE - 1) / SECTOR_SIZE;
    u32 livres = fat_count_free(fs);
    if (necessarios64 > livres) {
        fprintf(stderr, "Erro: espaco insuficiente (precisa de %llu clusters, ha %u livres).\n",
                (unsigned long long)necessarios64, livres);
        fclose(src);
        return -1;
    }
    u32 S = (u32)tam;
    u32 necessarios = (u32)necessarios64;

    //passos 4 e 5: arquivo vazio nao recebe cluster (primeiro = 0)
    u16 primeiro = 0;
    u16 anterior = 0;
    u32 restante = S;

    for (u32 k = 0; k < necessarios; k++) {
        u8 buffer[SECTOR_SIZE];
        memset(buffer, 0, sizeof(buffer)); //completa o ultimo setor com zeros

        size_t lidos = restante < SECTOR_SIZE ? restante : SECTOR_SIZE;
        if (fread(buffer, 1, lidos, src) != lidos) {
            fprintf(stderr, "Erro ao ler o arquivo de origem.\n");
            fat_free_chain(fs, primeiro); //desfaz so na memoria
            fclose(src);
            return -1;
        }
        restante -= (u32)lidos;

        //a) primeiro cluster livre, ja marcado como fim de cadeia
        u16 c = fat_find_free(fs);
        if (c == 0) {
            fprintf(stderr, "Erro: disco cheio.\n");
            fat_free_chain(fs, primeiro);
            fclose(src);
            return -1;
        }
        fs->fat[c] = FAT_EOF;

        //b) liga o anterior a c, ou guarda c como primeiro cluster
        if (anterior != 0) {
            fs->fat[anterior] = c;
        } else {
            primeiro = c;
        }
        anterior = c;

        //c) grava o pedaco no setor de c
        if (disk_write_sector(fs->fp, disk_cluster_to_sector(fs, c), buffer) != 0) {
            fprintf(stderr, "Erro ao gravar dados no disco.\n");
            fat_free_chain(fs, primeiro);
            fclose(src);
            return -1;
        }
    }
    fclose(src);

    //passo 7a: FAT1 e depois FAT2
    if (fat_flush(fs) != 0) {
        fat_free_chain(fs, primeiro);
        return -1;
    }

    //passo 6: preenche a entrada do diretorio
    DirEntry *e = &fs->root[slot];
    memset(e, 0, sizeof(DirEntry));
    memcpy(e->nome, nome, 11);
    e->atributos = ATTR_ARCHIVE;
    e->cluster = primeiro;
    e->tamanho = S;

    //passo 7b: diretorio por ultimo
    if (dir_flush(fs) != 0) {
        memset(e, 0, sizeof(DirEntry));
        return -1;
    }

    return 0;
}

//copia um arquivo do sistema de arquivos para o HD
int fs_copy_out(FS *fs, const char *src_name, const char *dest_path) {
    if (!fs || !fs->fp || !fs->fat || !src_name || !dest_path) {
        return -1;
    }

    //passo 1: converte o nome e procura a entrada
    char nome[11];
    if (to_8_3(src_name, nome) != 0) {
        fprintf(stderr, "Erro: nome '%s' invalido para o formato 8.3.\n", src_name);
        return -1;
    }

    int idx = dir_find_entry(fs, nome);
    if (idx < 0) {
        fprintf(stderr, "Erro: arquivo '%s' nao encontrado.\n", src_name);
        return -1;
    }

    //passo 2: cria o destino
    FILE *dst = fopen(dest_path, "wb");
    if (!dst) {
        perror("Erro ao criar o arquivo de destino");
        return -1;
    }

    //passo 3: c = primeiro cluster, restante = tamanho
    u16 c = fs->root[idx].cluster;
    u32 restante = fs->root[idx].tamanho;
    u32 passos = 0;

    //passo 4: segue a cadeia (arquivo vazio nao entra no laco)
    while (restante > 0) {
        u32 setor = disk_cluster_to_sector(fs, c);

        //cluster invalido ou cadeia em ciclo = FAT corrompida
        if (setor == 0 || passos++ > fs->total_clusters) {
            fprintf(stderr, "Erro: cadeia da FAT corrompida (cluster %u).\n", c);
            fclose(dst);
            remove(dest_path);
            return -1;
        }

        u8 buffer[SECTOR_SIZE];
        if (disk_read_sector(fs->fp, setor, buffer) != 0) {
            fprintf(stderr, "Erro ao ler o setor %u.\n", setor);
            fclose(dst);
            remove(dest_path);
            return -1;
        }

        size_t n = restante < SECTOR_SIZE ? restante : SECTOR_SIZE;
        if (fwrite(buffer, 1, n, dst) != n) {
            perror("Erro ao escrever o arquivo de destino");
            fclose(dst);
            remove(dest_path);
            return -1;
        }
        restante -= (u32)n;

        //so avanca se ainda sobrou conteudo
        if (restante > 0) {
            c = fs->fat[c];
        }
    }

    //passo 5: fecha o destino
    if (fclose(dst) != 0) {
        perror("Erro ao fechar o arquivo de destino");
        return -1;
    }

    return 0;
}

//monta "NOME.EXT" (sem espacos) a partir dos 11 bytes
static void format_name(const char nome[11], char out[13]) {
    int p = 0;

    for (int i = 0; i < 8 && nome[i] != ' '; i++) {
        out[p++] = nome[i];
    }

    if (nome[8] != ' ') {
        out[p++] = '.';
        for (int i = 8; i < 11 && nome[i] != ' '; i++) {
            out[p++] = nome[i];
        }
    }

    out[p] = '\0';
}

//lista os arquivos, o total e o espaco livre
void fs_list(const FS *fs) {
    if (!fs) {
        return;
    }

    u32 arquivos = 0;

    printf("%-12s %12s\n", "NOME", "TAMANHO");

    for (int i = 0; i < MAX_ROOT_ENTRIES; i++) {
        const DirEntry *e = &fs->root[i];
        u8 primeiro = (u8)e->nome[0];

        //0x00 = fim do diretorio
        if (primeiro == DIR_FREE_END) {
            break;
        }

        //pula apagadas, rotulo de volume e diretorios
        if (primeiro == DIR_DELETED ||
            (e->atributos & (ATTR_VOLUME_ID | ATTR_DIRECTORY))) {
            continue;
        }

        char nome[13];
        format_name(e->nome, nome);
        printf("%-12s %12u bytes\n", nome, e->tamanho);
        arquivos++;
    }

    printf("\n%u arquivo(s)\n", arquivos);
    printf("Espaco livre: %u bytes\n", fat_count_free(fs) * SECTOR_SIZE);
}

//remove um arquivo: diretorio primeiro, depois a FAT
int fs_remove(FS *fs, const char *name) {
    if (!fs || !fs->fp || !fs->fat || !name) {
        return -1;
    }

    char nome[11];
    if (to_8_3(name, nome) != 0) {
        fprintf(stderr, "Erro: nome '%s' invalido para o formato 8.3.\n", name);
        return -1;
    }

    int idx = dir_find_entry(fs, nome);
    if (idx < 0) {
        fprintf(stderr, "Erro: arquivo '%s' nao encontrado.\n", name);
        return -1;
    }

    u16 primeiro = fs->root[idx].cluster;

    //marca como apagada e grava o diretorio antes da FAT
    //(se falhar no meio, sobram no maximo clusters sem dono)
    fs->root[idx].nome[0] = (char)DIR_DELETED;
    if (dir_flush(fs) != 0) {
        return -1;
    }

    //arquivo vazio (cluster 0) nao tem cadeia
    if (primeiro != 0) {
        fat_free_chain(fs, primeiro);
    }

    //FAT1 e depois FAT2 (os dados nao sao apagados)
    return fat_flush(fs);
}