#!/bin/bash
# Genera el entregable datos_II-2026_10.tar.gz (IE-0624, Grupo 10).
# Contiene todo el codigo fuente necesario para compilar, los disenos, la
# documentacion (LaTeX y PDF si ya estan en docs/) y el firmware compilado.
# El README.md del repositorio se incluye como readme.md (nombre exigido).
# Uso: tools/empaquetar_entrega.sh      -> ../datos_II-2026_10.tar.gz
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"
NOMBRE=datos_II-2026_10
SALIDA="$(dirname "$R")/$NOMBRE.tar.gz"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

cd "$R"
echo "1/3 Compilando firmware..."
tools/compilar.sh > /dev/null

echo "2/3 Copiando archivos..."
mkdir -p "$TMP/$NOMBRE"
# Archivos versionados + nuevos sin versionar (respeta .gitignore), sin build_cli/
git ls-files -z -co --exclude-standard | grep -zv '^build_cli/' > "$TMP/lista.txt"
rsync -a --from0 --files-from="$TMP/lista.txt" ./ "$TMP/$NOMBRE/"
mv "$TMP/$NOMBRE/README.md" "$TMP/$NOMBRE/readme.md"
mkdir -p "$TMP/$NOMBRE/firmware_compilado"
cp build_cli/STM32DISCOVERY_DOOM.elf build_cli/STM32DISCOVERY_DOOM.bin "$TMP/$NOMBRE/firmware_compilado/"
# PDFs generados en Overleaf, si ya se guardaron en docs/
for f in docs/informe/*.pdf docs/presentacion/*.pdf; do
  [ -f "$f" ] && cp "$f" "$TMP/$NOMBRE/$f"
done

echo "3/3 Empaquetando..."
tar -C "$TMP" -czf "$SALIDA" "$NOMBRE"
ls -lh "$SALIDA"
echo "Contenido principal:"
tar -tzf "$SALIDA" | grep -E "^$NOMBRE/(readme.md|firmware_compilado/|docs/[^/]+/$|VirtualJoystick/hw)" | sort
