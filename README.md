# Sistema de Arquivos FAT16 (FS16)

Trabalho de **Sistemas Operacionais** — UNIOESTE, Ciência da Computação (2026).

**Equipe:** Pedro Miotto Mujica, Gabriel Costa de Moraes, Pedro Moraes Michalski

Implementação de um sistema de arquivos simplificado, baseado em **alocação encadeada com FAT16** e **gerenciamento de espaço livre pela própria FAT** (entrada `0x0000` = cluster livre). O disco pode ser um arquivo de imagem (`.img`) ou um dispositivo de bloco real (ex.: `/dev/sdb1`).

A especificação completa está em [`Especificação-SistemaArquivos.pdf`](Especificação-SistemaArquivos.pdf).

## Características

| Parâmetro | Valor |
| --- | --- |
| Tamanho do setor | 512 bytes |
| Setores por cluster | 1 (cluster = 512 B) |
| Byte order | little-endian |
| Tamanho da partição `T` | 64 a 65.535 setores |
| Cópias da FAT | 2 (FAT1 espelhada em FAT2) |
| Diretório raiz | 512 entradas de 32 B (32 setores), único diretório |
| Nomes | formato 8.3 (`A-Z`, `0-9`, `_`, `-`), maiúsculas |

### Layout do disco

| Região | Setor inicial | Tamanho | Conteúdo |
| --- | --- | --- | --- |
| Boot Sector | `0` | 1 | Assinatura `"FS16"` e parâmetros (`T`, `F`, ...) |
| FAT1 | `1` | `F` | Entradas de 16 bits (`FAT[0]=0xFFF8`, `FAT[1]=0xFFFF`) |
| FAT2 | `1 + F` | `F` | Cópia de backup da FAT1 |
| Diretório raiz | `1 + 2F` | 32 | 512 entradas de 32 bytes |
| Área de dados | `33 + 2F` | `N` | Clusters de dados |

Fórmulas:

- `F = ceil(2T / 512)`
- `N = T - 33 - 2F` (clusters numerados de `2` a `N + 1`)
- `setor(c) = (33 + 2F) + (c - 2)`

Valores da FAT: `0x0000` livre · `0xFFF7` defeituoso (ignorado) · `0xFFFF` fim de cadeia.

### Entrada de diretório (32 bytes)

| Offset | Tam. | Campo |
| --- | --- | --- |
| 0 | 11 | Nome (8 base + 3 extensão, sem ponto, preenchido com espaços) |
| 11 | 1 | Atributos (`0x20` = arquivo) |
| 12 | 14 | Ignorado (zeros) |
| 26 | 2 | Primeiro cluster (`0` se arquivo vazio) |
| 28 | 4 | Tamanho em bytes |

Primeiro byte do nome: `0x00` = livre/fim do diretório, `0xE5` = removido.

## Estrutura do repositório

```
fs.h     # constantes, structs (BootSector, DirEntry, FS) e protótipos
disk.c   # leitura/escrita de setores, format, open/close, cluster -> setor
fat.c    # FAT em memória, busca de cluster livre, liberação de cadeias
dir.c    # parser 8.3, diretório raiz, copy_in, copy_out, list, remove
main.c   # CLI
Makefile
test.sh  # testes (sha256sum)
```

| Módulo | Responsável |
| --- | --- |
| `fs.h`, `Makefile`, `disk.c`, `test.sh` | Pedro Miotto |
| `fat.c` | Gabriel Costa |
| `dir.c`, `main.c` | Pedro Michalski |

## Compilação

Requer `gcc` e `make` (Linux; necessário para acesso a `/dev`).

```bash
make          # gera o binário ./fs16
make clean    # remove objetos, binário e imagens
```

## Uso

```bash
./fs16 format <disco> <setores>          # formata (64 <= setores <= 65535)
./fs16 copyin <disco> <arquivo_hd> [nome_no_fs]   # HD -> sistema de arquivos
./fs16 copyout <disco> <nome_no_fs> <destino_hd>  # sistema de arquivos -> HD
./fs16 list <disco>                      # lista arquivos e espaço livre
./fs16 remove <disco> <nome_no_fs>       # remove arquivo
```

> Os nomes dos subcomandos acima devem coincidir com os implementados em `main.c`; ajuste este trecho se forem diferentes.

### Exemplo

```bash
./fs16 format disco.img 2048
./fs16 copyin disco.img foto.jpg FOTO.JPG
./fs16 list disco.img
./fs16 copyout disco.img FOTO.JPG foto_copia.jpg
sha256sum foto.jpg foto_copia.jpg      # devem ser idênticos
./fs16 remove disco.img FOTO.JPG
```

### Usando um pendrive (Linux)

```bash
sudo ./fs16 format /dev/sdb1 2048
```

> ⚠️ **Cuidado:** formatar um dispositivo real apaga o conteúdo. Confira o dispositivo com `lsblk`. O programa não cria nem trunca dispositivos de bloco; apenas verifica se há espaço suficiente.

## Garantias de consistência

- Ordem de escrita em `copy_in`: **Dados → FAT1/FAT2 → Diretório**.
- Ordem de escrita em `remove`: **Diretório → FAT1/FAT2**.
- FAT1 e FAT2 permanecem idênticas após qualquer alteração.
- Arquivo vazio: tamanho 0 e cluster 0 (sem alocação).
- Nome inválido ou duplicado é rejeitado; clusters `0xFFF7` nunca são alocados.

## Testes

```bash
./test.sh
```

Compara `sha256sum` de arquivos originais e extraídos e cobre casos extremos: `T = 64`, `T = 65535`, disco cheio e diretório cheio (512 arquivos).
