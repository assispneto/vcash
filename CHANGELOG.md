# Changelog

Todas as mudanças relevantes do firmware ficam registradas aqui.
O formato segue o [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/) e as versões seguem o [Versionamento Semântico](https://semver.org/lang/pt-BR/).

## [Não lançado]

### Pendente
- Calibrar a cédula de R$ 200,00.
- Gravar os áudios 0010 (nenhuma nota), 0011 (bateria fraca) e 0012 (bateria descarregada).
- Executar os testes unitários e os testes de integração na placa.

## [1.0.0] - 2026-12-06

Primeira versão modular do firmware. O comportamento é o mesmo da versão monolítica de referência; a mudança é de organização e qualidade do código.

### Adicionado
- Camada CORE (`core_estatistica`, `core_classificador`) sem dependência do Arduino, com testes unitários em Unity.
- Camada HAL (`hal_cor`, `hal_audio`, `hal_energia`) com configuração por struct.
- Catálogo de áudios como `enum class Mensagem` (`mensagens.h`).
- Serviços da aplicação: `console` (serial seguro entre tasks), `recursos` (filas, mutex e classe `Trava` com RAII), `voz` e `sistema`.
- Uma task do FreeRTOS por arquivo, criadas por `criarTarefas()`.
- Versão do firmware exibida ao ligar (`versao.h`).
- Verificações de configuração em tempo de compilação (`static_assert`).
- Compilação com `-Wall -Wextra`, sem avisos no código do projeto.
- Versões fixas da plataforma e das bibliotecas no `platformio.ini`.
- `.gitattributes`, `.editorconfig`, README, fluxogramas e áudios do cartão SD.
- Logo, fotos do protótipo, vídeo de demonstração e modelos 3D da case (`hardware/case`).

### Alterado
- Pinos em `pinout.h` e parâmetros em `app_config.h`, usando `constexpr` no lugar de `#define`.
- Tabela de calibração padronizada com limites inclusivos.
- `main.cpp` reduzido à montagem do sistema (composition root).
