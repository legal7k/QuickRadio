# QuickRadio · legal7k

**Nenhum arquivo da Rockstar Games é distribuído neste repositório ou no pacote de download.** O pacote não inclui executáveis do jogo, dados do jogo, músicas, artes, logos de estações ou fontes. Este mod é independente e não tem vínculo ou aprovação da Rockstar Games.

[Baixar a versão mais recente](https://github.com/legal7k/QuickRadio/releases/latest) · [English](README.md)

No modo história, troque de estação sem abrir o seletor. A interface mostra estação, música e artista por seis segundos quando há informações disponíveis. Cada troca reinicia o tempo.

- **Direita** avança uma estação.
- **Esquerda** volta uma estação. Com a interface fechada, o mod aguarda 350 ms para distinguir o toque duplo.
- **Dois toques à esquerda** deixam o jogo desligar o rádio com a interface fechada. Com ela aberta, o mod solicita duas trocas para trás e tenta religar o rádio se o jogo o desligar.
- **Segurar esquerda** mantém o seletor original. **Baixo** cancela a interface e dá prioridade aos dados do veículo.

## Instalação

1. Use Windows x64, jogo 1.0.2.1, ViceHook e VISE 1.2.2 com Luau e HUD ativos. Use apenas no modo história offline. O mod experimental acessa a memória do jogo e pode causar travamentos. Salve a partida e faça backup antes de instalar.
2. Feche o jogo e o launcher. Baixe QuickRadio-v0.9.9-win64.zip na página da versão e compare o SHA-256. O arquivo de código-fonte não contém o plugin compilado.
3. Copie o conteúdo das pastas plugins e scripts para as pastas correspondentes do launcher. Preserve seu QuickRadio.ini caso já tenha personalizado os tempos.
4. Entre em um veículo com o rádio ligado e toque à direita. Use Q para voltar uma estação e E para avançar. Evite conflitos com outras teclas do veículo. O modo de renderização depende do VISE. Forçar o modo interno com frame_gen_compat = off na seção vise do vise.ini desativa a geração de quadros nessa configuração. O mod não altera essa preferência.

O VISE lê os logos e a fonte condensada da instalação local do jogo. O texto aguarda até 300 ms pelo logo. Se ele não carregar, o texto aparece sozinho. A pasta QuickRadioUI é dispensável. O HUD 0.9.9 acompanha o plugin nativo 0.9.4.

Para remover, feche o jogo e retire somente plugins/QuickRadio.asi, plugins/QuickRadio.ini e scripts/QuickRadio.luau. Restaure os arquivos anteriores se necessário.

Desenvolvido por **legal7k**, com contribuições de código de Radio Wheel (qub3d2) e interface pública do VISE (letilav0). Veja os avisos de licença incluídos e as instruções de compilação no [README em inglês](README.md).
