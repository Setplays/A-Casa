# Rede, física e opções v0.0.5 — 30/12/2026

As suítes de lógica e integração passaram em Linux com Mesa, inclusive no modo clássico. Os testes de renderização terminaram sem erros OpenGL. O teste de interface verificou Tab, corrida com duas direções, cancelamento ao parar, C e Ctrl, modo leve e persistência das opções. Foram inspecionadas imagens dos três híbridos, dos punhos do Gosmento, do painel de 16 vagas e dos gráficos simplificados. A física foi testada colocando o corpo de um jogador e o de um zumbi no ar com o contador vencido.

A sala local com 16 participantes na preparação da Horda gerou um quadro de 5.716 bytes que ocupou 1.167 bytes após compactação. A proporção depende do estado da partida. A suíte TCP também simulou 180 ms sem entrega ao anfitrião e recebimentos irregulares. Em teste complementar local, uma pausa de 85 ms na resposta da sonda produziu uma medição de 85 ms nos dois lados. Um teste auxiliar comparou 160 quadros com diferentes tamanhos e proporções de zeros após codificação e leitura. Esses resultados não medem a latência pela internet ou pelo Radmin.

O instalador x64 foi extraído e o executável comparado com o compilado pelo MinGW. Não houve partida entre computadores físicos separados nem medição de FPS em hardware de entrada.

# Multiplayer v0.0.4 — 29/12/2026

Os testes TCP locais conectaram 15 convidados a um anfitrião. Conferiram as 16 posições iniciais da horda e a recusa da 17ª conexão nos dois modos. No Versus, o espectador tentou entrar na equipe cheia, permaneceu fora do combate e depois ocupou a vaga restante na outra equipe, completando 8 contra 8.

As suítes de lógica e integração passaram em Linux. Foram verificadas a seleção por teclado e por clique, a mudança de câmera e a volta à partida. A renderização com Mesa passou em modo normal e clássico. A verificação local do instalador comparou o executável extraído ao binário compilado para Windows x64. Não houve teste com 16 computadores físicos nem medição de latência pela internet.

# Inventário e ragdoll v0.0.3 — 29/12/2026

As sete suítes de lógica e os testes gráficos em Linux com Mesa passaram. A integração exercitou os atalhos de inventário e punhos, a troca de posições, a luneta e a migração de um arquivo antigo de controles. O teste foi repetido em modo clássico. Os testes de cinco quadros retornaram erro OpenGL zero.

O teste TCP local conferiu inventários independentes, armazenamento na mochila, troca de slots, reanimação, corpo articulado, desmembramento após a morte sem novo ponto e limpeza do corpo ao renascer. Foram inspecionadas capturas da luneta, do inventário e do HUD no Pátio 07. Não houve partida entre computadores físicos separados.

# Versus e atualização v0.0.2

Testes locais em Linux com GCC, FreeGLUT e Mesa. A suíte TCP usa processos de rede no mesmo computador. Confere distribuição 2 contra 2, tiro através de aliado sem dano, contagem de pontos, retorno, proteção inicial, fim de jogo, reinício e reorganização após saídas. A integração gráfica abre a sala do Pátio 07 e verifica que a tecla de spawn de zumbis fica desativada no Versus.

A suíte de metadados compara versões numericamente, filtra pré-releases e verifica o nome do instalador e o formato do SHA-256. Os dois modos gráficos passaram no teste de integração. A conferência do instalador por extração compara o executável e a licença do FreeGLUT. A instalação interativa de uma versão futura e partidas em computadores físicos separados ainda requerem validação.

# Clima e movimentação — 28/12/2026

As seis suítes de lógica passaram em Linux. Os testes adicionais cobrem o deslize contra uma parede, a altura sob uma viga e o retorno à posição em pé. A suíte TCP local conferiu a posição agachada, o deslize e o relógio do convidado em relação ao anfitrião.

A integração gráfica passou no Mesa com shaders ativos e no modo clássico forçado. Os testes usam os callbacks de C, Shift e Ctrl, verificam a chuva diurna, a noite seca e a remoção sucessiva do telhado e do teto. Os dois testes de renderização de cinco quadros retornaram erro OpenGL zero. Foram inspecionadas capturas externas, internas e da cidade.

O instalador x64 foi gerado com MinGW-w64 e NSIS e conferido por extração. A execução nativa no Windows, o desempenho em GPUs físicas e a conexão entre computadores separados não foram testados.

# Atualização Híbridos — 23/12/2026

Os testes foram executados em Linux com GCC, FreeGLUT, Mesa e servidor gráfico virtual.

- As seis suítes de lógica de `make test` e a suíte gráfica `make test-integration` passaram. Os dois testes de cinco quadros terminaram com erro OpenGL zero.
- Em `tests/test_hybrids.c`, um zumbi saiu da área externa e alcançou o jogador nos dois pisos da casa abandonada. O teste de corrida percorreu as escadas dos 16 prédios nos dois sentidos, incluindo uma posição forçada dentro dos degraus.
- Em 10 mil mordidas, ocorreram 6.937 infecções comuns, 1.024 transformações em Viral, 1.021 em Musculoso e 1.018 em Gosmento. A suíte também exercitou cruzados, uppercut, impacto de aliado contra parede, tentáculo, colisão com o chão e salto contra inimigo comum e gigante. A execução com AddressSanitizer e UndefinedBehaviorSanitizer passou com a detecção de vazamentos desativada.
- A suíte TCP local verificou o tentáculo contra jogador, soltura, estado híbrido, destruição do mapa e restauração ao reiniciar.
- O binário Windows x64 foi compilado com MinGW-w64. A integridade do instalador NSIS foi verificada por extração e comparação do binário e da licença. Não houve execução em Windows nem teste em computadores físicos separados.

## Histórico de versões anteriores

# Verificação de A Casa — agarramento e QTE

Verificado em 18/11/2026, Linux x86_64, GCC, FreeGLUT e Mesa por software.

- Compilação C11 de todos os fontes com `-Wall -Wextra -Wpedantic`: sem avisos.
- `make test`: passaram as três suítes de lógica (movimento/arma, zumbis e QTE).
- QTE: 12 pressionamentos, tecla segurada contando apenas uma vez, limite de tempo, um captor por vez, rejeição de agarrão através de parede e bloqueio de disparo.
- Sucesso: transição soco/empurrão, deslocamento do zumbi, proteção contra novo agarrão, atordoamento e retorno de rastejante à postura correta.
- Empurrão contra parede: o zumbi para antes de atravessar o collider.
- Falha: mordida, vida zero, queda animada antes da derrota, câmera a 0,24 m e sangue ativo.
- Cancelamento se o captor for removido e limpeza completa do estado ao reiniciar.
- AddressSanitizer e UndefinedBehaviorSanitizer sobre a suíte do QTE: passaram. LeakSanitizer desativado devido à limitação do ambiente de execução.
- Integração com contexto OpenGL: botão de spawn, tecla Z, headshot pelo clique, reset T, movimento bloqueado no agarrão, E reservado ao QTE sem abrir porta, recarga/tiro/mouse bloqueados, pausa sem avançar o cronômetro e sequência de sucesso pelos callbacks reais passaram.
- Renderização de agarrão, soco, empurrão, mordida, queda e derrota: cinco frames por fase, erro OpenGL zero em todas as fases.
- Imagens das fases conferidas visualmente: mãos segurando o zumbi, punho avançando, câmera inclinada durante a queda, sangue na tela e poça no chão.
- Título da janela, HUD, executável e projeto de compilação atualizados para A Casa.

Os testes de entrada invocam os callbacks reais com um contexto gráfico. Não foi feita uma sessão manual completa nem compilação nativa no Windows. O pacote contém fontes, documentação e testes, sem executáveis pré-compilados.

CMake é uma alternativa de compilação fornecida no pacote. Esta verificação usou Make/GCC, com bibliotecas gráficas disponibilizadas localmente para o ambiente de teste.
