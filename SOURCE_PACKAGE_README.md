# GTA V-Port 1.0.0

Port não oficial para Nintendo Switch original, baseado em GTAV-NX / gtav-recomp e na recompilação estática de GTA V (Xbox 360, Title Update 27) para ARM64.

**Desenvolvimento e alterações do port:** JJ (João). Créditos e licenças das bases e bibliotecas estão em [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) e [PORT_CONTRIBUTIONS.md](PORT_CONTRIBUTIONS.md).

## Estado do projeto

A versão 1.0.0, revisão interna EXT1, foi executada e testada em hardware real (Nintendo Switch). Durante o desenvolvimento da versão 1.0.0 foram exercitados a inicialização, o seletor de perfis e idiomas, gameplay no mundo aberto, salvamentos automático e manual e o indicador de FPS. Isso não equivale a testar todas as missões, todos os caminhos de código ou os três perfis finais sob condições idênticas.

### Limitações gráficas conhecidas

- Água: composição/refração abaixo da superfície pode exibir planos e recortes incorretos.
- Iluminação solar: a iluminação direta e as sombras solares podem não aparecer corretamente no mundo aberto.

Esses são os dois problemas principais mantidos nesta versão. Outros artefatos relatados durante o desenvolvimento não foram necessariamente retestados em todas as condições; não há garantia de ausência de outros bugs ou travamentos.

## Perfis configuráveis

| Perfil | Meta de desempenho | Resolução interna aproximada |
|---|---:|---:|
| Performance | 28–30 FPS | 448 × 252 |
| Equilíbrio | acima de 25 FPS | 704 × 396 |
| Qualidade | em torno de 20 FPS | 896 × 504 |

As metas não são garantia. Equilíbrio é o recomendado. Os três arquivos TOML estão em [perfis/](perfis/) e o [manual completo](MANUAL_TOML_GTA-V-Port_1.0.0.md) explica 214 variáveis, seus valores e riscos. As frequências de animação, scripts e física permanecem nos valores originais configurados.

## Compilação e instalação

Leia [BUILD_SWITCH.md](BUILD_SWITCH.md) e [README_UPSTREAM.md](README_UPSTREAM.md). Este é um pacote de código do port, não uma instalação pronta do jogo. Cada usuário fornece sua própria cópia e gera localmente a NRO e os shaders.

**Nenhum jogo, DLC, atualização proprietária, executável recompilado, shaderpack derivado, save ou captura de memória acompanha este ZIP.** A NRO e o shaderpack contêm material derivado do jogo e não são distribuídos neste repositório. Não publique as saídas da compilação ou a pasta privada do SD. O código do port e suas dependências mantêm as respectivas licenças. Não há afiliação com Rockstar Games, Take-Two Interactive, Microsoft ou Nintendo.

A compilação limpa a partir deste arquivo público ainda não foi executada de ponta a ponta; a reprodução exata da NRO e do shaderpack EXT1 não está certificada.
