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


int  dir_find_entry(const FS *fs, const char name_8_3[11]){

};
int  dir_find_free(const FS *fs){

};
int  fs_copy_in(FS *fs, const char *src_path, const char *dest_name){
    
};
int  fs_copy_out(FS *fs, const char *src_name, const char *dest_path){

};
void fs_list(const FS *fs){

};
int  fs_remove(FS *fs, const char *name){

};
