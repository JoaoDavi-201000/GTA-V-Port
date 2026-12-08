# Compilação local e instalação — Nintendo Switch

Este guia complementa o README da base, preservado em README_UPSTREAM.md. Use apenas dados obtidos de sua própria cópia do jogo. Não publique os binários do jogo recompilado ou os shaders extraídos.

## 1. Preparação

Use Linux/WSL ou macOS com Git, CMake, Ninja, Python 3.11+, toolchain C++ compatível, Docker e ferramentas de compilação de shaders (DXC, spirv-cross e UAM). O build Switch usa devkitA64, libnx e deko3d. Dependências adicionais são obtidas pelos scripts da base; não estão todas vendorizadas no ZIP.

Extraia o ZIP em um diretório Linux. Execute na raiz:

    ln -s sdk rexglue-sdk
    chmod +x tools/build_nro.sh tools/switch/build_uam.sh
    python3 tools/fetch_thirdparty.py
    mkdir -p gtav/assets

Forneça em gtav/assets/ o default.xex e default.xexp de sua própria cópia Xbox 360 TU27, conforme README_UPSTREAM.md. O código gerado deve permanecer local. O ícone padrão do libnx será usado quando não houver um ícone local.

## 2. Geração local e compilação

Compile o gerador ReXGlue SDK para seu sistema (veja sdk/CMakePresets.json). Exemplo Linux:

    (cd sdk && cmake --preset linux-amd64 && cmake --build --preset linux-amd64-release)

A partir de gtav/, execute o binário rexglue produzido pelo SDK com os argumentos --force codegen gtav_manifest.toml, conforme as instruções upstream. Após a geração, execute na raiz:

    python3 tools/apply_local_loading_hooks.py

O script acrescenta hooks autorais aos seis arquivos gerados localmente somente se os hashes da geração corresponderem ao baseline conhecido. Se divergir, ele para antes de escrever. Nenhum C++ gerado acompanha o repositório.

Siga o fluxo de build desktop da base para gerar os cabeçalhos dos shaders nativos, e depois o fluxo Switch:

    cmake -S gtav -B build/mac -G Ninja -DCMAKE_BUILD_TYPE=Release -DREXSDK_DIR="$PWD/sdk"
    cmake --build build/mac
    SOURCE_DATE_EPOCH=1796601600 JOBS=2 LTO=ON bash tools/build_nro.sh

O nome build/mac é o layout usado pelos scripts originais; não implica que o host necessariamente seja macOS. Dependências e flags podem precisar de ajuste no Linux/WSL. A NRO de saída é out/nx/gtav.nro.

## 3. Shaders locais

A sequência original exige que o cache de shaders seja produzido a partir do próprio jogo no build desktop. Veja README_UPSTREAM.md, tools/mac/shader_census.py e tools/switch/deko3d_shaders.py. Compile UAM conforme o script da base e gere o pack local:

    bash tools/switch/build_uam.sh
    python3 tools/mac/shader_census.py
    python3 tools/switch/deko3d_shaders.py
    python3 tools/switch/deko3d_pack.py

O resultado padrão é build/deko3d/shaders.pack. A revisão física EXT1 utilizou um pack privado com adaptações de shaders e metadados adicionais, inclusive entradas nativas e contratos indiretos. A cadeia original aqui incluída ainda não reproduz comprovadamente todas essas adaptações. Uma geração comum não é equivalente ao pack físico verificado. Não declare a compilação pública funcional ou idêntica até validar esses passos e a compatibilidade no console. As ferramentas são entregues como base de desenvolvimento, e não como instalador completo validado.

## 4. Preparar arquivos de execução privados

Somente depois de obter uma NRO e um pack compatíveis, prepare uma pasta local para o próprio console:

    python3 tools/prepare_switch_files.py --nro out/nx/gtav.nro --pack build/deko3d/shaders.pack --out private-install

Copie o conteúdo dessa pasta para sdmc:/switch/GTA-V-Port/ e acrescente separadamente os dados de sua própria cópia, na estrutura data/game e data/update utilizada pela base. Preserve saves, usuários e backups existentes. Inicie com memória integral de aplicativo; selecione Equilibrio.toml no menu inicial. A pasta perfis fica na raiz junto da NRO, não dentro de data/. Não publique private-install, assets, arquivos gerados ou caches.

Consulte o manual para alterar os TOMLs. Os três perfis finais são fornecidos separadamente; o fallback Default incorporado conserva o Equilíbrio da EXT1. O código público ainda requer um build limpo e testes comparáveis para confirmar suas saídas.
