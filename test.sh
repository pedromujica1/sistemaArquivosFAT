#!/usr/bin/env bash
set -euo pipefail

# Compila o projeto antes de rodar os testes
make -s

BIN="./fs16"
TMP=$(mktemp -d /tmp/fs16_test.XXXXXX)
trap 'rm -rf "$TMP"' EXIT

PASS=0
FAIL=0

ok() {
    echo "  [OK]   $1"
    PASS=$((PASS + 1))
}

fail() {
    echo "  [FAIL] $1"
    FAIL=$((FAIL + 1))
}

# Compara o hash sha256 de dois arquivos
check_sha256() {
    local orig="$1"
    local extr="$2"
    local label="$3"
    local h1 h2
    h1=$(sha256sum "$orig" | awk '{print $1}')
    h2=$(sha256sum "$extr" | awk '{print $1}')
    if [ "$h1" = "$h2" ]; then
        ok "$label (sha256 identico)"
    else
        fail "$label (sha256 diferente: $h1 != $h2)"
    fi
}

# Confere se FAT1 (setor 1) e FAT2 (setor 1+F) sao identicas
check_fats_equal() {
    local img="$1"
    local F="$2"
    local label="$3"
    local h1 h2
    h1=$(dd if="$img" bs=512 skip=1 count="$F" status=none | sha256sum | awk '{print $1}')
    h2=$(dd if="$img" bs=512 skip=$((1 + F)) count="$F" status=none | sha256sum | awk '{print $1}')
    if [ "$h1" = "$h2" ]; then
        ok "$label (FAT1 == FAT2)"
    else
        fail "$label (FAT1 != FAT2)"
    fi
}

echo "=== 1. Validacao de formatacao e disco invalido ==="
if ! "$BIN" format "$TMP/bad1.img" 63 >/dev/null 2>&1; then ok "T=63 recusado"; else fail "T=63 aceito"; fi
if ! "$BIN" format "$TMP/bad2.img" 65536 >/dev/null 2>&1; then ok "T=65536 recusado"; else fail "T=65536 aceito"; fi

echo "nao e um disco" > "$TMP/lixo.img"
if ! "$BIN" list "$TMP/lixo.img" >/dev/null 2>&1; then
    ok "Disco nao formatado recusado"
else
    fail "Disco nao formatado aceito"
fi

echo "=== 2. copyin, list, copyout e sha256sum ==="
"$BIN" format "$TMP/d.img" 200 >/dev/null
: > "$TMP/vazio.bin"
printf "A" > "$TMP/um.bin"
dd if=/dev/urandom of="$TMP/exato.bin" bs=512 count=1 status=none
dd if=/dev/urandom of="$TMP/dois.bin" bs=513 count=1 status=none
dd if=/dev/urandom of="$TMP/grande.bin" bs=1 count=10000 status=none

"$BIN" copyin "$TMP/d.img" "$TMP/vazio.bin" VAZIO.BIN >/dev/null
"$BIN" copyin "$TMP/d.img" "$TMP/um.bin" um.bin >/dev/null
"$BIN" copyin "$TMP/d.img" "$TMP/exato.bin" >/dev/null
"$BIN" copyin "$TMP/d.img" "$TMP/dois.bin" DOIS >/dev/null
"$BIN" copyin "$TMP/d.img" "$TMP/grande.bin" GRANDE.DAT >/dev/null
check_fats_equal "$TMP/d.img" 1 "Apos copyin"

"$BIN" copyout "$TMP/d.img" vazio.bin "$TMP/out_vazio.bin" >/dev/null
"$BIN" copyout "$TMP/d.img" UM.BIN "$TMP/out_um.bin" >/dev/null
"$BIN" copyout "$TMP/d.img" EXATO.BIN "$TMP/out_exato.bin" >/dev/null
"$BIN" copyout "$TMP/d.img" dois "$TMP/out_dois.bin" >/dev/null
"$BIN" copyout "$TMP/d.img" GRANDE.DAT "$TMP/out_grande.bin" >/dev/null

check_sha256 "$TMP/vazio.bin"  "$TMP/out_vazio.bin"  "Arquivo vazio (0 B)"
check_sha256 "$TMP/um.bin"     "$TMP/out_um.bin"     "Arquivo 1 B"
check_sha256 "$TMP/exato.bin"  "$TMP/out_exato.bin"  "Arquivo 512 B (1 cluster exato)"
check_sha256 "$TMP/dois.bin"   "$TMP/out_dois.bin"   "Arquivo 513 B (2 clusters)"
check_sha256 "$TMP/grande.bin" "$TMP/out_grande.bin" "Arquivo 10000 B (multi-cluster)"

echo "=== 3. Nomes 8.3 invalidos, duplicados e diretorio na origem ==="
for bad in "muitolongo.txt" "a.html" "a b.txt" ".txt" "a.b.txt" "acao!.txt"; do
    if ! "$BIN" copyin "$TMP/d.img" "$TMP/um.bin" "$bad" >/dev/null 2>&1; then
        ok "Nome invalido recusado: '$bad'"
    else
        fail "Nome invalido aceito: '$bad'"
    fi
done

if ! "$BIN" copyin "$TMP/d.img" "$TMP/um.bin" UM.BIN >/dev/null 2>&1; then
    ok "Nome duplicado recusado"
else
    fail "Nome duplicado aceito"
fi

if ! "$BIN" copyin "$TMP/d.img" "$TMP" PASTA.TMP >/dev/null 2>&1; then
    ok "Copyin de diretorio recusado"
else
    fail "Copyin de diretorio aceito"
fi

echo "=== 4. Remocao, reaproveitamento (0xE5) e fragmentacao ==="
"$BIN" format "$TMP/frag.img" 100 >/dev/null
dd if=/dev/urandom of="$TMP/f1.bin" bs=512 count=3 status=none
dd if=/dev/urandom of="$TMP/f2.bin" bs=512 count=2 status=none
dd if=/dev/urandom of="$TMP/f3.bin" bs=512 count=3 status=none
dd if=/dev/urandom of="$TMP/f4.bin" bs=512 count=4 status=none

"$BIN" copyin "$TMP/frag.img" "$TMP/f1.bin" F1.BIN >/dev/null
"$BIN" copyin "$TMP/frag.img" "$TMP/f2.bin" F2.BIN >/dev/null
"$BIN" copyin "$TMP/frag.img" "$TMP/f3.bin" F3.BIN >/dev/null
"$BIN" remove "$TMP/frag.img" F2.BIN >/dev/null
check_fats_equal "$TMP/frag.img" 1 "Apos remove"

"$BIN" copyin "$TMP/frag.img" "$TMP/f4.bin" F4.BIN >/dev/null
check_fats_equal "$TMP/frag.img" 1 "Apos reaproveitamento"

"$BIN" copyout "$TMP/frag.img" F1.BIN "$TMP/of1.bin" >/dev/null
"$BIN" copyout "$TMP/frag.img" F3.BIN "$TMP/of3.bin" >/dev/null
"$BIN" copyout "$TMP/frag.img" F4.BIN "$TMP/of4.bin" >/dev/null
check_sha256 "$TMP/f1.bin" "$TMP/of1.bin" "F1 integro apos fragmentacao"
check_sha256 "$TMP/f3.bin" "$TMP/of3.bin" "F3 integro apos fragmentacao"
check_sha256 "$TMP/f4.bin" "$TMP/of4.bin" "F4 fragmentado integro"

echo "=== 5. Limite minimo (T=64) e disco cheio ==="
"$BIN" format "$TMP/min.img" 64 >/dev/null
SZ=$(stat -c%s "$TMP/min.img")
if [ "$SZ" -eq $((64 * 512)) ]; then ok "T=64 tamanho exato ($SZ B)"; else fail "T=64 tamanho incorreto ($SZ B)"; fi
check_fats_equal "$TMP/min.img" 1 "T=64 inicial"

dd if=/dev/urandom of="$TMP/maior.bin" bs=512 count=30 status=none
dd if=/dev/urandom of="$TMP/cheio.bin" bs=512 count=29 status=none

if ! "$BIN" copyin "$TMP/min.img" "$TMP/maior.bin" BIG.BIN >/dev/null 2>&1; then
    ok "Arquivo maior que espaco livre recusado"
else
    fail "Arquivo maior que espaco livre aceito"
fi

"$BIN" copyin "$TMP/min.img" "$TMP/cheio.bin" CHEIO.BIN >/dev/null
if ! "$BIN" copyin "$TMP/min.img" "$TMP/um.bin" EXTRA.BIN >/dev/null 2>&1; then
    ok "Disco cheio recusou arquivo de 1 B"
else
    fail "Disco cheio aceitou arquivo de 1 B"
fi

"$BIN" copyin "$TMP/min.img" "$TMP/vazio.bin" ZERO.BIN >/dev/null && ok "Arquivo vazio aceito com disco cheio" || fail "Arquivo vazio falhou com disco cheio"
"$BIN" copyout "$TMP/min.img" CHEIO.BIN "$TMP/out_cheio.bin" >/dev/null
check_sha256 "$TMP/cheio.bin" "$TMP/out_cheio.bin" "Disco cheio (29 clusters)"

echo "=== 6. Diretorio cheio (512 arquivos) ==="
"$BIN" format "$TMP/dirfull.img" 64 >/dev/null
for i in $(seq 1 512); do
    "$BIN" copyin "$TMP/dirfull.img" "$TMP/vazio.bin" "F${i}.TXT" >/dev/null
done

if ! "$BIN" copyin "$TMP/dirfull.img" "$TMP/vazio.bin" "F513.TXT" >/dev/null 2>&1; then
    ok "513o arquivo recusado (diretorio cheio)"
else
    fail "513o arquivo aceito"
fi

if "$BIN" list "$TMP/dirfull.img" | grep -q "^512 arquivo"; then
    ok "list exibiu 512 arquivos"
else
    fail "list nao exibiu 512 arquivos"
fi

"$BIN" remove "$TMP/dirfull.img" F250.TXT >/dev/null
"$BIN" copyin "$TMP/dirfull.img" "$TMP/vazio.bin" NOVO.TXT >/dev/null && ok "Reaproveitou slot 0xE5 em diretorio cheio" || fail "Falhou ao reaproveitar slot em diretorio cheio"

echo "=== 7. Limite maximo (T=65535) ==="
"$BIN" format "$TMP/max.img" 65535 >/dev/null
SZ=$(stat -c%s "$TMP/max.img")
if [ "$SZ" -eq $((65535 * 512)) ]; then ok "T=65535 tamanho exato ($SZ B)"; else fail "T=65535 tamanho incorreto ($SZ B)"; fi
check_fats_equal "$TMP/max.img" 256 "T=65535 inicial"
"$BIN" copyin "$TMP/max.img" "$TMP/grande.bin" BIG.DAT >/dev/null
check_fats_equal "$TMP/max.img" 256 "T=65535 apos copyin"
"$BIN" copyout "$TMP/max.img" BIG.DAT "$TMP/out_max.bin" >/dev/null
check_sha256 "$TMP/grande.bin" "$TMP/out_max.bin" "T=65535 copyin/copyout"

echo ""
echo "========================================"
echo "RESULTADO FINAL: $PASS passaram, $FAIL falharam"
echo "========================================"
[ "$FAIL" -eq 0 ]
