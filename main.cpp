name: Build PS4 PKG

on:
  workflow_dispatch:
  push:
    branches: [main]

jobs:
  build:
    runs-on: ubuntu-22.04
    env:
      GH_TOKEN: ${{ github.token }}
    steps:
      - name: Traer tu codigo
        uses: actions/checkout@v4

      - name: Instalar dependencias
        run: |
          sudo apt-get update
          sudo apt-get install -y clang lld make unzip

      - name: Descargar OpenOrbis (toolchain para Linux)
        run: |
          mkdir -p $HOME/oo && cd $HOME/oo
          R=OpenOrbis/OpenOrbis-PS4-Toolchain
          for tag in $(gh release list --repo $R --limit 15 --json tagName --jq '.[].tagName'); do
            n=$(gh release view $tag --repo $R --json assets --jq '.assets|length')
            echo "Release $tag -> $n archivos"
            if [ "$n" -gt 0 ]; then
              gh release view $tag --repo $R --json assets --jq '.assets[].name'
              gh release download $tag --repo $R --pattern '*inux*' --clobber || gh release download $tag --repo $R --clobber
              break
            fi
          done
          ls -la
          for f in *.tar.gz; do [ -f "$f" ] && tar -xzf "$f"; done
          for f in *.zip; do [ -f "$f" ] && unzip -q "$f"; done
          ls -la

      - name: Clonar samples
        run: |
          git clone --depth 1 https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain.git $HOME/oo-src

      - name: Compilar tu app y generar PKG
        run: |
          TC=$(dirname $(find $HOME/oo -name link.x | head -n 1))
          echo "Toolchain en: $TC"
          export OO_PS4_TOOLCHAIN=$TC
          chmod +x $TC/bin/linux/* || true

          echo "--- Diagnostico de librerias y cabeceras ---"
          ls $TC/lib | grep -i -E "pad|videoout|userservice|kernel" || true
          echo "--- Estructura del mando ---"
          H=$(grep -rl "OrbisPadData" $TC/include | head -n 5)
          echo "$H"
          for f in $H; do sed -n '/OrbisPadData/,/}/p' $f | head -n 40; done || true
          grep -rn -i "touch" $TC/include/orbis | head -n 20 || true
          grep -rn "PIXEL_FORMAT" $TC/include/orbis | head -n 10 || true

          cd $HOME/oo-src/samples/hello_world
          cp $GITHUB_WORKSPACE/main.cpp hello_world/main.cpp

          mkdir -p sce_sys/about
          if [ ! -f sce_sys/about/right.sprx ]; then
            F=$(find $HOME/oo $HOME/oo-src -name right.sprx | head -n 1)
            if [ -n "$F" ]; then
              echo "Copiando right.sprx desde $F"
              cp "$F" sce_sys/about/right.sprx
            else
              echo "right.sprx no encontrado, creando archivo vacio"
              : > sce_sys/about/right.sprx
            fi
          fi

          make LIBS="-lc -lkernel -lc++ -lSceVideoOut -lScePad -lSceUserService"

      - name: Juntar el PKG
        run: |
          mkdir -p $GITHUB_WORKSPACE/out
          find $HOME/oo-src/samples/hello_world -name '*.pkg' -exec cp {} $GITHUB_WORKSPACE/out/ \;
          ls -la $GITHUB_WORKSPACE/out

      - name: Subir PKG
        uses: actions/upload-artifact@v4
        with:
          name: ps4-pkg
          path: out/*.pkg
          if-no-files-found: error
