# Captura de renderizacao D3D12

Execute `gameplay.py --dump-shaders` para gravar os HLSLs em
`user/rpcs3/cache/shaderlog`. Criar `user/dump_targets` durante a execucao
solicita uma captura dos attachments conhecidos no proximo present. Os dados
ficam em `user/targets-*/surfaces.csv` e arquivos binarios. Execute:

```powershell
python scripts/diagnostics/decode_d3d12_targets.py <pasta-targets>
```

Isso gera imagens individuais e `contact-sheet.png`, sem capturar a tela
fisica. A leitura sincroniza a GPU e deve ficar fora da janela de desempenho.
Criar `user/stop.request` encerra o teste de forma controlada; essa execucao
nao comprova estabilidade pelo tempo originalmente solicitado.

`d3d12_depth_alias_test` verifica na GPU a reinterpretacao de D24S8 e D32FS8
como RGBA8, incluindo profundidade float, stencil e largura sem alinhamento.
Tambem verifica selecao condicional com operandos NaN/Inf. `--unpatched`
reproduz a selecao antiga por lerp e deve falhar. Esses testes de componente
nao substituem a revisao visual do menu e da gameplay.

`d3d12_texel_conversion_test` verifica na GPU os controles por canal de gamma,
normais assinadas de 8/16 bits, expansao de faixa, precedencia das flags, alpha
kill e codificacao sRGB de saida com alpha preservado. A opcao `--unpatched`
usa o processamento antigo e deve falhar. Os valores lidos de um render target
float sao comparados com uma referencia numerica CPU; nao basta compilar HLSL.
O mesmo teste verifica remapeamento ARGB por SRVs reais na GPU, incluindo
formatos RGBA, troca de canais, luminancia e constantes de formato. A opcao
`--unpatched-remap` reproduz a omissao antiga do remapeamento e deve falhar.
O teste tambem verifica PKB/UPB, PK4/UP4 e os formatos de 16 bits em um render
target UINT, comparando os bits empacotados e os valores assinados extraidos.
`--unpatched-packing` reproduz a ordem de bytes antiga e a copia de Z para W.
`--unpatched-half` reproduz o antigo caminho sem arredondamento correto dos
temporarios de 16 bits. A referencia CPU independente inclui subnormais,
overflow, valores negativos, zero com sinal, infinito e NaN.

Com `--dump-shaders`, criar `user/dump_cubes` solicita a leitura das seis faces
dos cubemaps amostrados no frame seguinte. O resultado fica em `user/cubes-*`
e pode ser lido pelo mesmo decoder. Isso permite investigar iluminacao por
ambiente sem alterar a exposicao da imagem final.

As capturas devem ser produzidas pelo runner em desktop privado, com controle
virtual, sem instalar MSIX ou certificados. Um frame com HUD ou apenas pixels
nao pretos nao comprova renderizacao completa do cenario e personagem.
