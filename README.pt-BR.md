# Sewage Slope Planner (perfil da rede de esgoto)

[English](README.md)

Mod para Workers & Resources: Soviet Republic que mostra a inclinação do encanamento de esgoto, testa se ele vai escoar e sugere onde pôr uma bomba. Funciona em redes prontas ou em projeto.

Precisa do jogo na versão **1.2.0.9** (64 bits) e do **Tesmio Loader 0.4.6**. Em outra versão do jogo ele fica inativo e anota o motivo em `tesmioloader.log`.

![Perfil do cano e a conferência de altura ao posicionar um conector](workshop/screenshots/heights.jpg)

## Instalar e remover

**Pela Oficina Steam:** inscreva-se no item e abra o jogo pelo iniciador do Tesmio, com `SewageSlopePlanner.dll` marcado. Para remover, cancele a inscrição.

**À mão:** com o jogo fechado, copie `SewageSlopePlanner.dll` para `tesmioloader\plugins`, na pasta do jogo. Para remover, apague esse arquivo.

Use só uma das duas formas. O mod não grava nada nos saves.

## Usar

**Ctrl+Shift+E** liga e desliga. Enquanto estiver ligado, há uma faixa no alto da tela.

**Clique num cano de esgoto** para abrir o perfil:
- A linha marrom é o terreno. A verde é cano bom; a vermelha tracejada é trecho ruim; a mais grossa é o trecho clicado.
- **Testar rede** lista todos os problemas da rede, e não só os do caminho mostrado. A janela se atualiza sozinha quando você constrói, liga ou demole algo.
- **Ir até o problema** leva a câmera à linha marcada. Clique em outro problema ou sugestão para marcá-lo.
- **Caminho 1 de N** aparece quando mais de um caminho passa pelo cano.

**Clique numa construção de esgoto** para ver as alturas dela. Ela vira a referência. Ao posicionar a próxima, um quadro junto ao mouse diz se passa e, se não passar, quantos metros baixar ou subir o terreno.

**Esc** solta a construção do mouse ou fecha a janela do jogo; sem nenhuma das duas, limpa a referência.

## O que ele não verifica

- Capacidade do cano e energia das bombas.
- Se há espaço para a bomba sugerida.
- O cano que ainda está sendo arrastado com o mouse.

Ele sugere no máximo uma bomba por trecho ruim. Se nenhuma servir, diz quantos metros faltam.

## A regra do jogo

O jogo compara só as pontas, de um prédio ao seguinte: a entrada precisa ficar menos de 2 m acima da saída. Subidas no meio do cano não contam.

## Configurar (opcional)

O `SewageSlopePlanner.ini`, ao lado da DLL, muda a tecla, o idioma (`auto`, `pt` ou `en`) e a posição inicial dos quadros. Uma atualização pela Oficina troca esse arquivo: para manter suas escolhas, copie-o para a pasta `tesmioloader`.

## Compilar

`./build.ps1 -Target test` roda os testes; `-Target plugin` gera `build/SewageSlopePlanner.dll`; `-Target tool` gera `build/esgoto_save.exe`, que testa uma cópia de save sem abrir o jogo. Requer PowerShell 7 e as Build Tools 2022 da Microsoft.

## Licença

GNU GPL v3, a mesma do Tesmio Loader, cujo cabeçalho (`third_party/tesmio/tesmio_api.h`) este projeto usa. Texto em [LICENSE](LICENSE).

Escrito com a ajuda do Claude Opus 5.5. Sem ligação com a 3DIVISION ou a Hooded Horse.
