# rgds-guide

[English](README.md)

Um leitor de guias pequeno e rápido para o **Anbernic RG DS** com **ROCKNIX**.
O jogo fica na tela de cima e o guia na de baixo, controlado pelo toque.

É um protótipo inicial, não um complemento finalizado.

## Instalação

Não precisa de ferramentas no computador nem digitar nada no console.

1. Baixe o `rgds-guide.zip` na
   [página de Releases](https://github.com/MegaManx3163/rgds-guide/releases).
2. Ligue o Wi-Fi e o compartilhamento de arquivos do console e abra
   `\\<ip-do-console>\games-roms\ports` no computador.
3. Descompacte tudo nessa pasta.
4. No console, atualize a lista de jogos, abra **Ports** e execute
   **Install RGDS Guide**. Uma página de boas-vindas aparece na tela de baixo.

Para remover, execute **Uninstall RGDS Guide**. Seus guias são mantidos.

### Opcional: navegador para o GameFAQs

Execute **Install GameFAQs Browser** em Ports. Ele baixa o Mozilla Firefox (cerca
de 80 MB, 400 MB instalado) e adiciona o botão **GameFAQs** à lista de guias.

1. Abra um jogo, aperte **L1 + X**, toque nos três riscos e em **GameFAQs**.
2. Encontre um guia tocando nos links. Não é possível digitar, porque a janela
   nunca tira o foco do jogo.
3. Toque em **Salvar nos guias** em cada seção desejada. Ele guarda a página que
   você está vendo, como Ctrl+S, e nunca abre outras páginas sozinho.
4. Toque em **X**. As seções salvas viram um único guia na lista.

O Firefox fica fixo na versão testada e não se atualiza, portanto não recebe
correções de segurança. Use-o apenas para guias.

## Uso

Aperte **L1 + X** para abrir ou fechar. Ele abre o guia com o mesmo nome do jogo
em execução (`Meu Jogo.sfc` e `Meu Jogo.txt` ou `.htm`); se não houver, mostra a lista.

- Arraste para rolar, ou arraste a barra da direita.
- **Buscar**, no menu de seções, procura no guia; toque num resultado para ir até ele.
- **+ Marcar** guarda o ponto onde você está. Os marcadores aparecem acima das
  seções; segure um para remover.
- O botão de tópicos abre o menu de seções, com **A-** e **A+** para o tamanho do texto.
- O botão de três riscos lista os guias em `/storage/roms/guides` e na pasta do último jogo.
- A seta para baixo abre um teclado já preenchido com o nome do jogo, para buscar
  e baixar um guia.
- Os guias são separados por sistema, com o do jogo atual primeiro. Os downloads vão
  para `/storage/roms/guides/<sistema>/`; coloque os seus lá também, usando o nome
  da pasta de ROMs (`snes`, `psx`, ...).
- Para apagar um guia, segure o nome na lista, solte e confirme.
- O X fecha. O guia reabre onde você parou.
- O idioma segue o do EmulationStation (português do Brasil ou inglês).

Os guias **não são traduzidos**: o StrategyWiki está em inglês.

### Seus próprios guias

Copie arquivos `.txt` para `/storage/roms/guides`. Para uma página salva no
navegador ("Página da Web, completa"), copie o arquivo `.htm` **e** a pasta
`_files`, sem renomear nenhum dos dois.

### Outros sites

Edite `/storage/roms/guides/sources.txt`, uma linha por site:
`Nome | endereço do api.php`. Só funcionam wikis MediaWiki. Verifique se o site
permite antes de adicionar.

## Feito com IA

O código e este texto foram escritos por uma IA, o **Claude Sonnet 5.6**
(Anthropic), usando o Claude Code. Uma pessoa teve a ideia, dirigiu o trabalho e
testou no console. O código não passou por revisão independente.

## Onde foi testado

Um único aparelho: Anbernic RG DS com ROCKNIX `20261226`, em 28 de dezembro de
2026. Algumas funções ainda não foram testadas à mão; veja a tabela detalhada no
[README em inglês](README.md#tested-on).

## Guias e direitos autorais

Nenhum guia está incluído. Eles pertencem aos autores. Use suas cópias para uso
próprio e respeite os termos do site de origem. O GameFAQs não permite download
automático, por isso este projeto não faz isso.

## Licença

GPL-2.0-or-later.
