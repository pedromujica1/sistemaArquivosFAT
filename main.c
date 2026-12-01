#include <fs.h>
#include <errno.h>

static void uso(const char *prog) {
    fprintf(stderr,
        "Uso:\n"
        "  %s format  <disco> <setores>                    (64 a 65535)\n"
        "  %s copyin  <disco> <arquivo_hd> [nome_no_fs]    HD -> sistema de arquivos\n"
        "  %s copyout <disco> <nome_no_fs> <destino_hd>    sistema de arquivos -> HD\n"
        "  %s list    <disco>\n"
        "  %s remove  <disco> <nome_no_fs>\n",
        prog, prog, prog, prog, prog);
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        uso(argv[0]);
        return 1;
    }

    const char *cmd   = argv[1];
    const char *disco = argv[2];

    //format nao abre o disco: ele cria/zera a imagem
    if (strcmp(cmd, "format") == 0) {
        if (argc != 4) {
            uso(argv[0]);
            return 1;
        }

        char *fim = NULL;
        errno = 0;
        long t = strtol(argv[3], &fim, 10);
        if (errno != 0 || *fim != '\0' || fim == argv[3] ||
            t < MIN_SECTORS || t > MAX_SECTORS) {
            fprintf(stderr, "Erro: setores deve ser um inteiro entre %d e %d.\n",
                    MIN_SECTORS, MAX_SECTORS);
            return 1;
        }

        return disk_format(disco, (u16)t) == 0 ? 0 : 1;
    }

    //demais comandos precisam de um disco ja formatado
    FS fs;
    if (disk_open(disco, &fs) != 0) {
        return 1;
    }

    int rc = 1;

    if (strcmp(cmd, "copyin") == 0 && (argc == 4 || argc == 5)) {
        rc = fs_copy_in(&fs, argv[3], argc == 5 ? argv[4] : NULL) == 0 ? 0 : 1;
        if (rc == 0) printf("Arquivo copiado para o sistema de arquivos.\n");
    }
    else if (strcmp(cmd, "copyout") == 0 && argc == 5) {
        rc = fs_copy_out(&fs, argv[3], argv[4]) == 0 ? 0 : 1;
        if (rc == 0) printf("Arquivo extraido para '%s'.\n", argv[4]);
    }
    else if (strcmp(cmd, "list") == 0 && argc == 3) {
        fs_list(&fs);
        rc = 0;
    }
    else if (strcmp(cmd, "remove") == 0 && argc == 4) {
        rc = fs_remove(&fs, argv[3]) == 0 ? 0 : 1;
        if (rc == 0) printf("Arquivo removido.\n");
    }
    else {
        uso(argv[0]);
    }

    disk_close(&fs);
    return rc;
}