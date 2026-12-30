# A Casa v0.0.5

[Baixar A_Casa_Setup.exe para Windows x64](https://github.com/Setplays/A-Casa/releases/latest/download/A_Casa_Setup.exe)

## Rede, gráficos e movimento

Segure **Tab** na Horda ou no Versus para ver os participantes, a situação de cada um e o ping em milissegundos até o anfitrião. O anfitrião aparece com 0 ms. Os três pontos indicam que a primeira medição ainda está em andamento. O valor é uma média suavizada do tempo de ida e volta das mensagens do jogo, incluindo o processamento. Não é o tempo entre cada par de convidados.

Os convidados enviam controles periodicamente a 60 Hz e antecipam ações e mudanças de direção na próxima consulta de rede. O recuo e o clarão locais são previstos. O anfitrião confirma os disparos, a munição e os acertos. O jogo compacta as atualizações sem perda e evita repetir os dados de destruição quando o mapa permanece igual.

Em **Configurações → Gráficos e movimento**, personalize luz e sombras, texturas, partículas, chuva, destroços e detalhes do cenário. **Modo leve** desliga as seis opções. Reative cada uma conforme preferir. As opções são locais e não alteram colisões, destruição ou regras da sala. O ciclo de dia e noite permanece ativo com iluminação simplificada.

- **Correr → Alternar**. Pressione Shift enquanto anda. Solte todas as direções para encerrar a corrida ou pressione Shift outra vez. Para correr novamente depois de parar, dê um novo toque enquanto se move.
- **Agachar → Alternar**. Toque em C ou Ctrl para agachar. Toque novamente para levantar. Durante a corrida, o primeiro toque inicia o deslize.
- Ambos começam em **Segurar**. As preferências são salvas com os controles.

Jogadores e zumbis vivos em ragdoll reiniciam a contagem para levantar sempre que ficam sem apoio. O Gosmento tem gosma preta em movimento, o Viral ganha garras e marcas no rosto e o Musculoso tem ombros e punhos maiores. Os híbridos preservam partes do uniforme humano.

## Inventário, mira e corpos

Abra o inventário com **I**. Clique na arma e no destino ou use uma tecla de **1 a 4**. Se ambas as armas estiverem nos atalhos, elas trocam de lugar. Se a arma vier da mochila, a anterior vai para a mochila. Clique em **Mochila** para guardar sem perder munição. Pressione **I** ou **Esc** para fechar. Se todos os atalhos estiverem vazios, devolva uma arma a um deles e selecione-a. A organização vale para a partida e continua após renascer no Versus. A partida em rede continua enquanto o painel está aberto.

O HUD mostra a arma equipada. A silhueta translúcida abaixo indica a próxima arma permitida na ordem dos atalhos, voltando ao primeiro depois do quarto. Com os punhos equipados, mostra a arma para a qual **F** retorna. Os controles padrão de punhos e fumaça mudaram para **F** e **5**, respectivamente. Confira suas teclas em **Configurações → Controles** se já usava atalhos personalizados.

Com a AWP, segure o botão direito para usar a luneta de 4×. Solte para sair. Enquanto mira, a sensibilidade cai para um quarto do valor configurado. A recarga interrompe a mira.

Na morte, a câmera acompanha o corpo articulado. Use o mouse para girar a visão. Impactos de tiros podem separar a cabeça ou os membros, inclusive após a morte. Os danos se acumulam até o resgate, a troca de mapa, o reinício ou o retorno do jogador no Versus. Acertos no corpo já eliminado não contam como novos abates. A reanimação na horda continua possível.

Todos os jogadores precisam da v0.0.5. A medição de ping e a compactação das mensagens mudaram o protocolo de rede.

## Versus no Pátio 07

Em **Multiplayer**, o anfitrião escolhe **Criar Versus**. Os convidados informam o IPv4 e a porta TCP do anfitrião e clicam em **Conectar**. A porta padrão é 27840. O anfitrião pode conferir os dados em **Esc → Multiplayer**. Pelo terminal, use `a_casa.exe --versus` para hospedar ou `a_casa.exe --join IPV4` para entrar. Todos precisam instalar a mesma versão.

- Ao entrar, clique na opção desejada ou pressione **1** para Azul, **2** para Vermelho ou **3** para Espectador. Cada equipe aceita até oito jogadores. As 16 vagas incluem o anfitrião e os espectadores.
- Use **M** ou **Esc → Equipes e espectador** para mudar de função. Há um intervalo de cinco segundos após entrar em uma equipe ou sair dela. Para assistir, use os botões esquerdo e direito do mouse para alternar entre jogadores vivos, mova o mouse para girar a câmera e pressione **Espaço** para ver o mapa.
- A partida precisa de pelo menos um jogador de cada lado. A primeira equipe a marcar 15 abates vence. O anfitrião reinicia com **T**.
- O pátio tem um corredor central sob o pórtico amarelo e duas rotas laterais. As caixas e os contêineres podem ser destruídos. As paredes externas delimitam o mapa.
- As teclas **1–4** selecionam as quatro armas disponíveis desde o início. **F** equipa os punhos e **E** chuta. Tiros na cabeça causam dano dobrado. Não há dano entre aliados, zumbis ou resgate nesse modo.
- O retorno leva três segundos. A proteção inicial dura dois segundos ou até o primeiro ataque. Para enfrentar zumbis com amigos, escolha **Criar horda**.

## Atualização pelo GitHub

Se você ainda usa a v0.0.1, instale a versão atual manualmente. Desde a v0.0.2, abrir o jogo normalmente no Windows inicia uma consulta em segundo plano à última versão estável de Setplays/A-Casa. O menu principal exibe a situação da consulta. Se houver versão superior, o jogo pede autorização, baixa o instalador por HTTPS e confere seu SHA-256 com o valor publicado pelo GitHub. Só depois abre o assistente e fecha o jogo. Conclua a instalação no mesmo diretório. O arquivo `%APPDATA%\A_Casa.ini` mantém os controles e a sensibilidade.

A consulta é opcional para jogar. Recusar o download ou estar offline mantém a versão instalada. A verificação volta a ocorrer ao abrir o jogo. Os modos iniciados diretamente pela linha de comando não interrompem a partida para consultar atualizações.

Para publicar, use tags numéricas como `v0.0.5`, ajuste GAME_VERSION em src/update.h, a versão do menu e DisplayVersion no instalador. Anexe `A_Casa_Setup.exe` com esse nome na publicação original. O diagnóstico `a_casa.exe --verify-release` baixa a última versão em memória e valida o resumo sem executar o instalador. Códigos de saída 0 indicam sucesso, 2 falha na consulta e 3 falha no download ou no resumo.


Pequeno FPS acadêmico em C11 com OpenGL clássico, GLU e FreeGLUT. O mapa contém a casa principal, jardim, floresta e três cabanas com interiores acessíveis. Os personagens usam geometria simples. As texturas são geradas pelo jogo, sem arquivos externos.

## Clima e movimentação

O ciclo dura oito minutos de simulação. A partida começa de manhã. A primeira chuva começa após 50 segundos, ganha força durante 14 segundos e termina aos 128 segundos. A chuva se repete quatro minutos depois. O sol se põe aos 3 min 20 s, e o dia volta aos 7 min 20 s. O relógio acompanha a troca de mapas. Use esta mesma versão em todos os computadores da sessão.

Os shaders GLSL 1.20 usam um mapa de sombras de 2048 × 2048, iluminação do sol e da lua, clarão dos disparos, nuvens, névoa e reflexos especulares nas superfícies horizontais expostas. A chuva usa um mapa de alturas atualizado quando há destruição. As bordas de cobertura são aproximadas. O efeito de água é visual e não altera a aderência.

Use OpenGL de compatibilidade com suporte a framebuffer, textura de profundidade e shaders. Em máquinas sem esses recursos, o jogo tenta usar a iluminação simplificada com variação de cor, chuva e neblina, sem sombras dinâmicas. Para forçar esse modo, defina a variável de ambiente A_CASA_CLASSICO=1 antes de iniciar o jogo.

Equipe os punhos com **F** e segure **Shift** enquanto se move para ver o balanço alternado dos braços. Quando ganhar velocidade no chão, pressione **C** ou **Ctrl** para deslizar na direção atual. O impulso perde força por até 0,74 segundo. Segure para continuar agachado ou solte para levantar quando houver espaço. Os dois comandos podem ser remapeados. A chaminé passou para **J** no padrão. Se houver conflito com um controle personalizado, confira as atribuições em Configurações.

## Instalar e jogar no Windows

Execute o instalador `A_Casa_Setup.exe` em um Windows de 64 bits e abra **A Casa** pelo atalho na área de trabalho ou pelo menu Iniciar. O instalador inclui o jogo e o FreeGLUT incorporado ao executável. A opção de desinstalar fica em **Aplicativos instalados**.

- **Jogo solo** inicia uma partida individual.
- **Configurações** ajusta a sensibilidade do mouse de 25% a 300%. O jogo guarda o valor para a próxima abertura.
- **Multiplayer → Criar horda** inicia uma partida na rede local. A porta padrão é **27840**. Aperte **Esc → Multiplayer** para ver os endereços IPv4 do anfitrião e a porta da sessão.
- No segundo computador, abra **Multiplayer**, digite o IPv4 e a porta informados pelo anfitrião e selecione **Conectar**. Os computadores devem estar na mesma rede. Se o Windows pedir acesso ao jogo pelo Firewall, permita na rede privada.
- **Esc** abre o menu da partida. **Jogar** volta ao jogo, e **Retornar à tela inicial** encerra a sessão atual. Uma partida LAN continua enquanto o menu está aberto.

## Configurar e executar no Windows

Extraia `A_Casa.zip`. A pasta `A_Casa` contém `Makefile`, `README.md` e `src`. Abra **MSYS2 UCRT64** e, se extraiu em Downloads, execute:

```sh
cd /c/Users/caminho/para/A_Casa
make
./a_casa.exe
```


O executável desta versão é **`a_casa.exe`**. Esta seção descreve a compilação a partir do código-fonte.

Para uma instalação inicial, instale [MSYS2](https://www.msys2.org/), abra **MSYS2 UCRT64**, atualize com `pacman -Syu` (reabra o terminal se solicitado) e instale:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-freeglut make
```

Depois execute os comandos de compilação acima. O terminal UCRT64 encontra as DLLs necessárias; para abrir pelo Explorer ou distribuir o jogo, as DLLs de runtime da mesma arquitetura precisam estar acessíveis.

Compilação direta, sem Make:

```sh
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic -Isrc src/main.c src/lan.c src/zombie_render.c src/grapple_render.c src/game.c src/world.c src/zombies.c src/grapple.c -o a_casa.exe -lfreeglut -lopengl32 -lglu32 -lws2_32 -liphlpapi -lwinhttp -lbcrypt -lm
```

## Cooperativo em rede local

O multiplayer LAN aceita 16 pessoas ao todo. Um hospeda e até 15 entram usando o IPv4 e a porta do anfitrião. Todos precisam usar a mesma versão. Como alternativa ao menu, abra um terminal na pasta do executável. No computador anfitrião, execute:

```sh
./a_casa.exe --host
```

No anfitrião, use `ipconfig` para localizar o endereço IPv4 do adaptador Wi-Fi ou Ethernet usado na partida. No segundo computador, use o IPv4 encontrado no lugar do exemplo:

```sh
./a_casa.exe --join 192.168.1.23
```

No Linux, troque `a_casa.exe` por `a_casa`. Para testar no mesmo computador, abra até 16 janelas e conecte os convidados a `127.0.0.1`.

No Dev-C++, adicione `src/lan.c` ao projeto junto com os demais fontes e configure os parâmetros do linker em uma única linha:

```text
-lfreeglut -lopengl32 -lglu32 -lws2_32 -liphlpapi -lwinhttp -lbcrypt -lm
```

Depois de compilar pelo Dev-C++, use o PowerShell na pasta onde o executável foi gerado. Se ele se chama `A Casa.exe`, os comandos são:

```powershell
& ".\A Casa.exe" --host
& ".\A Casa.exe" --join 192.168.1.23
```

Execute o comando correspondente a cada computador. A conexão usa IPv4 e TCP na porta **27840**. Se o Firewall do Windows solicitar acesso no anfitrião, permita na rede privada. Use apenas uma LAN confiável. O modo usa conexão direta, sem senha, matchmaking ou serviço pela internet.

O HUD mostra a ocupação da sala e o seu número de jogador. Os companheiros têm cores diferentes. Todos compartilham o mapa, as portas, os zumbis, as caixas de munição e o contador de abates. Cada um tem sua própria arma, vida e QTE. Os zumbis continuam a se mover e atacar durante o QTE. Até cinco podem agarrar a mesma pessoa. Os companheiros veem a arma equipada, os passos, a corrida em surto, o recuo e a recarga. Tiros de outros jogadores causam dano durante o surto. O anfitrião pode reiniciar a partida para todos com **T**. **Esc** abre o menu sem pausar a partida LAN. O comando sem argumentos abre o menu inicial.

Para reduzir as travadas em conexões como o Radmin, o convidado aplica o próprio movimento imediatamente e ajusta a posição conforme as confirmações do anfitrião. Os movimentos dos companheiros e zumbis são suavizados entre atualizações. O HUD indica quando o fluxo de atualizações atrasa. Disparos, acertos, compras e interações ainda dependem da confirmação do anfitrião. Todos precisam usar a mesma compilação.

Se um jogador cair, um companheiro pode chegar perto e segurar **E** por **3 segundos** para levantá-lo com **50 de vida**. Soltar a tecla ou sair do alcance interrompe o progresso. Pressione **G** para arrastar o corpo e **G** de novo para soltá-lo antes de reanimar. Quem arrasta anda mais devagar, pode abrir portas com **E** e continua sujeito aos ataques da horda. Você interage com o companheiro caído mais próximo disponível. Se todos caírem, o anfitrião pode reiniciar com **T**.

## Ondas e loja

Uma partida nova começa com seis zumbis. O total aumenta a cada onda. A partir da segunda, são adicionados três zumbis por jogador além do anfitrião. A chance de um zumbi nascer especial começa na segunda onda, sobe oito pontos percentuais por onda e chega a 80%. A preparação de 60 segundos começa quando o último inimigo da onda cai. Durante o intervalo, **B** abre a loja, **V** vota para avançar e as caixas de munição das casas são reabastecidas. No solo, um voto basta. No multiplayer, todos os jogadores conectados precisam votar. O relógio da loja continua correndo. A compra é confirmada pelo anfitrião.

### Rotas e objetivos

Cada onda concluída rende **$100 por jogador conectado**. Nas ondas 5, 15, 25 e seguintes, a equipe escolhe entre buscar recursos na cidade ou caçar na mata. Nas ondas 10, 20, 30 e seguintes, escolhe entre a casa abandonada e a base militar. Vote com **1** ou **2**. A maioria vence assim que todos votarem ou após 30 segundos. Em empate vale o voto do anfitrião. Se ele não votar, vale a opção 1.

| Destino | Objetivo compartilhado | Armas e recursos |
|---|---|---|
| Cidade | Recolher 15 comidas e 10 águas. Lojas e escritórios têm interior e escadas para o terraço | Pistola e escopeta |
| Mata | Abater 5 cervos. Aparece um por onda e o próximo substitui o que escapar | Pistola, M4A4 e AWP |
| Casa abandonada | Completar as 5 ondas | Pistola, escopeta e armadilhas |
| Base militar | Completar as 5 ondas com apenas zumbis especiais | Todas as armas |

Na cidade, lojas de roupa, padarias, conveniências e escritórios têm móveis próprios e entradas voltadas para a rua. Os prédios têm de 6,75 a 8,10 metros. As escadas internas dão acesso aos terraços, e os zumbis podem escalar as fachadas. Ao ultrapassar o beiral, o jogador cai até o solo e pode continuar se movendo.

O mapa novo começa com 30 segundos de preparação. Na cidade e na mata, se o objetivo estiver incompleto após a quinta onda do local, a equipe tem até 60 segundos para terminá-lo. A expedição acaba se o prazo vencer. Armas fora da lista do mapa ficam no inventário e podem voltar a ser equipadas em outro destino.

A casa abandonada tem escada funcional, móveis e janelas nos dois andares. Na preparação, abra a loja com **B** e compre a escopeta de fio ($100), a armadilha de urso ($75) ou os machados de queda ($125). A compra instala a armadilha em um ponto marcado da casa. Ela dispara contra zumbis próximos e se rearma após alguns segundos.

Caminhe sobre o dinheiro para coletá-lo. Cada zumbi abatido tem 1% de chance de soltar 12 balas de pistola. Vacinas são recolhidas por jogadores infectados e aplicadas imediatamente. Enquanto alguém estiver infectado, a morte de qualquer zumbi especial tem 10% de chance de soltar uma vacina. O primeiro surto começa após cerca de 22 segundos, e os seguintes após 27 segundos. Pressione **E** 9 vezes no primeiro surto e mais três vezes a cada surto posterior. Nos dois segundos antes do surto, o personagem baixa a cabeça e leva as duas mãos às têmporas. Durante o surto, ele guarda a arma e corre de mãos vazias como um Viral. Quando agarra um companheiro, a vítima pode apertar **E** repetidamente para escapar com um soco e um empurrão. Se falhar, a mordida transmite a infecção e a solta. O captor ainda pode encerrar o próprio surto com **E**, o que também libera a vítima.

| Zumbi | Dinheiro | Comportamento |
|---|---:|---|
| Comum | $1 | Agarrão com QTE. Cai com um tiro na cabeça ou três no corpo. |
| Viral | $3 | Corre, manca após o primeiro acerto na perna e rasteja após um acerto na outra. Cai com três tiros na cabeça. |
| Gosmento | $5 | Puxa a vítima por um tentáculo, que o parceiro pode cortar com um disparo. |
| Musculoso | $10 | Maior e mais lento. Aguenta 12 tiros no corpo ou 8 na cabeça. Se agarrar alguém, quatro acertos na cabeça durante o agarrão interrompem o ataque e o atordoam por três segundos. |
| Infeccioso | $3 | Ao morder, pode transmitir a infecção ou transformar o jogador em híbrido. |

| Arma | Preço | Munição | Funcionamento |
|---|---:|---:|---|
| Pistola | Inicial | $25 por 36 | Um disparo por clique. |
| Escopeta | $250 | $40 por 16 | Quatro projéteis espalhados por disparo. |
| M4A4 | $350 | $50 por 60 | Automática. Cada impacto vale dois. |
| AWP | $600 | $150 por 8 | Elimina os demais zumbis com um tiro. O Musculoso exige três no peito ou dois na cabeça. Recarrega em 2,8 s entre disparos, enquanto houver reserva. |

Use **1–4** para equipar uma arma comprada, **R** para recarregar e segure o botão do mouse para manter o fogo da M4A4. O Musculoso e o Gosmento têm ataques que exigem a intervenção de um parceiro para o resgate. No solo, mantenha distância. Use a mesma versão em todos os PCs.

## Punhos, híbridos e destruição

Use **F** para trocar entre a arma e os punhos. **1 a 4** também selecionam armas já compradas. Configure os botões em Configurações → Controles. Segure o botão esquerdo para encadear cruzado de esquerda, cruzado de direita e uppercut. Aproxime-se para acompanhar o recuo do alvo. Após uma pausa, a sequência volta ao primeiro cruzado. Durante a reação, o corpo tenta apoiar os pés e recuperar a postura antes de cair. Os socos em aliados não tiram vida.

Cada mordida do Infeccioso em um jogador humano tem 30% de chance de gerar um híbrido. Cada tipo tem 10% de chance por mordida. Nos outros 70%, vale a infecção comum. A transformação encerra a infecção comum e dura até o reinício da partida. Híbridos continuam usando armas e podem atravessar mapas sem perder os poderes.

| Tipo | Como usar |
|---|---|
| Musculoso | Equipe os punhos e ataque. Os golpes têm mais força, arrancam braços e podem explodir a cabeça em um golpe fatal. |
| Gosmento | Com punhos, mire e segure o botão direito. Mova a câmera para balançar o alvo e solte para arremessar. Choques fortes ferem zumbis e podem separar membros. Também funciona em aliados livres. |
| Viral | Segure Shift para correr a 13 m/s e use espaço para saltar mais alto. Com os punhos, mire em um zumbi e pressione o botão direito para saltar sobre ele. Contra um Musculoso, o ataque é direcionado às costas e ao pescoço. |

Paredes, portas, escadas e coberturas são divididas em seções. Tiros e socos acumulam dano. Um corpo arremessado com velocidade suficiente pode abrir uma passagem de uma vez. A madeira cede antes da alvenaria. As partes soltas giram, caem e geram estilhaços ao atingir o piso. O anfitrião determina as aberturas e os impactos. Os efeitos visuais dos destroços são calculados em cada PC e desaparecem após alguns segundos.

A destruição é local. O jogo remove peças imediatamente acima de alguns apoios destruídos, sem calcular o colapso integral de um edifício. Terreno e limites externos permanecem fixos. As aberturas persistem entre as ondas do mesmo mapa. Reiniciar ou mudar de mapa restaura as construções. Todos os jogadores precisam atualizar o jogo para a mesma versão.

## Agarrão e quick time event

Quando um zumbi ativo chega a até 1,15 m, com passagem livre e o jogador no chão, ele inicia o agarrão. A câmera se volta para ele, seus braços avançam e as mãos do jogador aparecem segurando-o. Zumbis rastejantes também podem agarrar: erguem o tronco durante a luta, preservando o estado das pernas.

Virais com as pernas intactas podem saltar sobre o jogador quando estão próximos e têm passagem livre. O impacto derruba a vítima e inicia o mesmo QTE, com o Viral por cima tentando morder. Os tiros que atingem zumbis, cervos ou jogadores em surto geram respingos e partículas de sangue nos pontos de impacto.

Após uma aproximação de 0,45 s, começa o desafio:

- Aperte e solte **E doze vezes em quatro segundos**.
- A barra amarela indica o esforço; a barra vermelha indica o tempo restante.
- Segurar E não conta como vários apertos. Pressões durante a aproximação ainda não somam esforço.
- Durante a luta, movimento, mouse, pulo, arma, recarga e interação com portas ficam bloqueados. E é reservado ao desafio.
- No modo solo, Esc pausa a luta e o cronômetro. Para continuar, pressione Esc ou selecione Jogar no menu.
- A horda continua ativa. Cada zumbi adicional que agarra a vítima acrescenta quatro toques, até 28 com cinco captores. Um Musculoso ou Gosmento sozinho continua exigindo a intervenção de um parceiro.

**Sucesso:** o jogador dá um soco, estende os braços e empurra o zumbi. O empurrão respeita paredes e outros inimigos; ele pode parar antes de percorrer toda a distância se houver obstáculo. O zumbi fica brevemente atordoado, e há uma proteção de 4 s contra um novo agarrão. Rastejantes voltam a rastejar. O soco serve para abrir espaço; a regra de três tiros no corpo continua contando apenas os disparos.

**Falha:** o zumbi avança a cabeça e morde. A vida vai a zero; a câmera cai e gira até ficar a aproximadamente 24 cm do chão. Há respingos e escorrimentos estilizados na tela, uma poça no chão e, após a animação, a tela de derrota. Pressione **T** para reiniciar.

Para testar o agarrão comum, deixe um zumbi comum se aproximar durante a onda.

## Chute e ferimentos

Em combate, aperte **E** para chutar um zumbi à sua frente a até **3,2 m**. O pé primeiro recua, avança até o ponto de contato e depois recolhe. O impulso começa quando a bota chega ao alvo. Portas, reanimação, agarrões e surto têm prioridade quando disponíveis.

Ao cair por um chute ou por um disparo fatal, o zumbi conserva a aparência e a pose que tinha no impacto. Durante a queda, as pernas se articulam em coxas e canelas. Joelhos e cotovelos dobram em direções opostas dentro de faixas angulares aproximadas. Pescoço, quadris e ombros têm limites de movimento próprios. Cabeça, tronco, braços e pernas colidem entre si, com membros separados e com peças de outros ragdolls. Os contatos transferem impulso. Quando um corpo em movimento atinge outro zumbi com força suficiente, o segundo também pode cair e derrubar o próximo. Paredes impedem a propagação. Um zumbi que sobrevive se levanta ou volta a rastejar.

Os tiros deixam feridas separadas na mesma peça do corpo. Acertar novamente a mesma área aprofunda a lesão, expondo carne e osso. Os ferimentos permanecem no cadáver e novos tiros ainda deixam marcas sem contabilizar outro abate. Impactos fortes ou repetidos podem separar membros. No multiplayer, o anfitrião simula o contato, as quedas e os ferimentos. Todos precisam usar a mesma versão.

## Arma, dano e zumbis

| Região atingida | Resultado |
|---|---|
| Cabeça | Morte com um tiro, inclusive rastejando ou saindo do chão |
| Tronco, braços ou pernas | Morte no terceiro acerto acumulado fora da cabeça |
| Pernas | Primeiro tiro já conta como um acerto e inicia queda e rastejamento permanente |
| Pernas durante a saída da terra | O zumbi termina de emergir, cai e passa a rastejar |

O tiro é hitscan e atinge somente a primeira região visível do primeiro zumbi no caminho. Paredes, portas, móveis, troncos, chão e telhados bloqueiam o raio. As regiões de acerto acompanham as mesmas peças e transformações das poses desenhadas. Folhagem decorativa não bloqueia tiros.

A pistola tem 12 balas por carregador, 48 de reserva inicial, cadência de 0,23 s e recarga manual de 1,6 s. Cada clique dispara uma vez. Há uma caixa de 24 balas em cada construção, coletável uma única vez.

A primeira tentativa de spawn ocorre após meio segundo. Conforme a onda avança, o intervalo entre tentativas cai de cerca de 1,5 s até 0,5 s. Há 32 posições simultâneas, compartilhadas com cadáveres ainda visíveis. Zumbis restantes entram conforme houver espaço.

Os pontos são sorteados entre 8 e 23 m do jogador, em solo externo livre e com caminho alcançável. O zumbi leva 3 s para emergir, com braços cavando, subida gradual, monte de terra, rachaduras e partículas. Apenas as partes já expostas podem ser atingidas. Depois de sair, persegue o jogador com navegação em grade e desvio de obstáculos. Caminha a 1,5 m/s ou rasteja a 0,62 m/s. Na casa abandonada, os zumbis podem empurrar a porta e usar a escada para perseguir jogadores no segundo andar.

Cadáveres permanecem por alguns segundos. O slot é liberado após 6 s. T reinicia mapa, vida, arma, inimigos, QTE e sangue. A partida volta para a primeira onda.

## Controles

Em **Configurações → Controles**, clique em uma ação e pressione uma letra, número, seta, Shift, Ctrl, espaço ou botão do mouse. Uma tecla já ocupada troca de função com a anterior. Esc cancela a captura. As alterações ficam salvas no mesmo arquivo da sensibilidade. O menu continua usando o clique esquerdo e Esc.

Segure Shift enquanto se move para correr a 8 m/s. Para dar uma voadora, corra, pule e aperte E no ar. O impulso inicial vale 2,5 vezes o de um chute comum. A distância depende de obstáculos e de colisões. Portas e resgates próximos têm prioridade sobre o chute.

Na horda cooperativa, o chute derruba o aliado sem descontar vida. Durante a queda, use o mouse para girar a câmera em terceira pessoa. Após pelo menos 1,3 s de apoio contínuo e com espaço livre, a animação de levantar leva cerca de 0,42 s. Ao terminar, a visão retorna à primeira pessoa. Jogadores em surto, agarrados ou já caídos ficam protegidos do chute. Todos os PCs devem instalar a mesma versão.

Os zumbis vivos ganham uma silhueta dourada visível através das paredes quando restam até três inimigos na onda ou após 60 segundos de combate. O limite de três inclui os que ainda vão surgir. A preparação não conta para o tempo.

### Teclas padrão

| Entrada | Ação |
|---|---|
| WASD | Mover |
| Tab | Manter pressionado para ver a sala e o ping |
| Shift | Segurar para correr |
| G | Arrastar ou soltar aliado caído |
| 1 a 4 | Equipar arma do atalho |
| I | Organizar armas e mochila |
| Botão direito com a AWP | Segurar para mirar |
| Mouse | Olhar |
| Clique esquerdo | Atirar ou selecionar uma opção de menu |
| R | Recarregar |
| F | Alternar entre punhos e arma |
| Botão esquerdo com punhos | Socar ou manter sequência |
| Botão direito com punhos | Tentáculo do Gosmento ou salto do Viral |
| Espaço | Pular |
| E | Chutar em combate, interagir com portas, segurar para reanimar ou apertar repetidamente para escapar de um agarrão |
| B / V | Abrir a loja / votar para encerrar a preparação |
| T | Reiniciar a partida |
| C ou Ctrl | Segurar para agachar. Pressionar durante uma corrida para deslizar. |
| J | Reiniciar animação da chaminé |
| 5 | Emitir fumaça |
| H | Mostrar/ocultar ajuda |
| Esc | Abrir o menu de pausa ou retomar |
| Menu de pausa | Configurações de sensibilidade ou retorno à tela inicial |

## Linux — Debian/Ubuntu

```sh
sudo apt update
sudo apt install build-essential freeglut3-dev libglu1-mesa-dev
make
./a_casa
```

Requer ambiente gráfico e suporte a OpenGL clássico. O protótipo usa modo imediato e GLU; não solicite um contexto exclusivo de perfil core.

## Testes

Testes da lógica sem depender de janela ou bibliotecas OpenGL:

```sh
make test
```

Incluem munição, movimento, dano regional, navegação, spawn, ondas, votação, compra e sincronização de loja, ataques especiais, infecção, vacina e os dois desfechos do QTE. O desafio tem testes de tecla segurada, exclusividade do captor, paredes, empurrão, proteção após escapar, rastejante, câmera no chão e reset.

Teste dos callbacks reais e da renderização, com dependências gráficas e um display disponível:

```sh
make test-integration
```

Criação de contexto e cinco frames:

```sh
./a_casa --smoke-test
./a_casa --smoke-test --enemy-render-test
./a_casa --smoke-test --qte-preview=grab
```

Cenas estáticas para conferir as animações por fase:

```sh
./a_casa --qte-preview=grab
./a_casa --qte-preview=punch
./a_casa --qte-preview=push
./a_casa --qte-preview=bite
./a_casa --qte-preview=fall
./a_casa --qte-preview=dead
```

Estas prévias são estáticas. Para jogar, execute normalmente sem argumentos ou pressione T para iniciar a partida.

## CMake (alternativo)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

O executável é `a_casa`, com extensão `.exe` no Windows, na pasta de saída do gerador. Os testes do CTest não precisam de display; `test_integration` deve ser executado separadamente com display.

Para compilar apenas os testes de lógica:

```sh
cmake -S . -B build-tests -DBUILD_GAME=OFF
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

## Organização

| Arquivo | Responsabilidade |
|---|---|
| `src/main.c` | Janela, entrada, câmera, HUD e simulação integrada |
| `src/game.h` / `src/game.c` | Movimento, colisões, arma, portas e coleta |
| `src/world.c` | Construções, jardim, floresta, móveis e caminhos |
| `src/zombies.h` / `src/zombies.c` | Estados, dano, hitboxes, disparos, spawn e navegação |
| `src/zombie_render.h` / `src/zombie_render.c` | Desenho dos zumbis e efeitos de terra |
| `src/grapple.h` / `src/grapple.c` | Agarramento, entradas do QTE, sucesso, falha, empurrão e câmera |
| `src/grapple_render.h` / `src/grapple_render.c` | Mãos em primeira pessoa, barras, sangue e poça |
| `tests/test_game.c` | Lógica original |
| `tests/test_zombies.c` | Combate e navegação |
| `tests/test_grapple.c` | QTE e desfechos |
| `tests/test_integration.c` | Eventos e renderização com contexto OpenGL |

Ajuste `QTE_TAPS` e `QTE_SECONDS` em `grapple.h` para mudar a dificuldade. Outros tempos das fases estão no mesmo arquivo.

As animações são procedurais. A física dos zumbis usa limites articulares, volumes de colisão orientados para as peças do corpo e colisões aproximadas com o cenário. A navegação em grade e o corpo rastejante podem limitar o deslocamento em espaços apertados.

Referências de configuração: [FreeGLUT](https://freeglut.sourceforge.net/docs/api.php), [MSYS2](https://www.msys2.org/docs/environments/) e [pacote FreeGLUT UCRT64](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-freeglut).


## Gerar o instalador

Compile uma versão gráfica Windows x64 com MinGW-w64 e FreeGLUT ligado estaticamente. Com a pasta de cabeçalhos e o arquivo `libfreeglut_static.a` do FreeGLUT já construído para o mesmo compilador, o comando no terminal MinGW é:

```sh
gcc -std=c11 -O2 -DFREEGLUT_STATIC -Isrc -I/c/caminho/para/freeglut/include \
    src/main.c src/lan.c src/zombie_render.c src/grapple_render.c \
    src/game.c src/world.c src/zombies.c src/grapple.c \
    /c/caminho/para/libfreeglut_static.a -mwindows -static -s \
    -lopengl32 -lglu32 -lgdi32 -lwinmm -lws2_32 -liphlpapi -lwinhttp -lbcrypt -lm -o a_casa.exe
```

Com o NSIS instalado, gere o pacote pelo PowerShell na pasta do projeto. Substitua o caminho da licença pelo `COPYING` do FreeGLUT usado na compilação:

```powershell
makensis "/DGAME_EXE=$PWD\a_casa.exe" "/DFREEGLUT_LICENSE=C:\freeglut\COPYING" "/DSETUP_EXE=$PWD\A_Casa_Setup.exe" installer/A_Casa.nsi
```
