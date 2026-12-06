<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/img/logo_escuro.png">
    <img src="docs/img/logo.png" alt="VCash" width="420">
  </picture>
</p>

# VCash

Dispositivo embarcado que identifica cédulas do Real pela cor e anuncia o valor por voz, voltado a pessoas com deficiência visual. Nesta versão, o VCash é um equipamento de uso fixo, pensado para ficar no caixa ou no balcão de estabelecimentos comerciais.

Projeto da disciplina de Sistemas Embarcados, Engenharia da Computação, UFC Campus Sobral.

<p align="center">
  <img src="docs/img/demo.gif" alt="Cedula inserida na fenda e botao pressionado" width="360">
</p>

Vídeo completo do funcionamento, com áudio: [`docs/video/funcionamento.mp4`](docs/video/funcionamento.mp4).

## Como funciona

1. O usuário insere a cédula na fenda da case e aperta o botão.
2. O ESP32 acende os LEDs e lê as cores com dois sensores TCS34725 (7 amostras, média entre sensores e mediana).
3. A leitura é convertida para HSV e comparada com a base de calibração.
4. O DFPlayer Mini anuncia o valor no alto-falante. Se o módulo de áudio falhar, o buzzer toca um padrão de bipes.

Após 60 s sem uso, o sistema entra em deep sleep. O próprio botão o acorda e já faz a leitura. A bateria de reserva é monitorada: abaixo de 3,5 V o sistema avisa "bateria fraca" e abaixo de 3,3 V desliga de forma segura, registrando o evento na memória não volátil.

![Fluxo geral](docs/img/fluxo_geral.png)

## Protótipo

| Montado | Por dentro |
|---|---|
| ![VCash fechado com as cedulas](docs/fotos/vcash_fechado.jpg) | ![Componentes internos identificados](docs/fotos/vcash_interno.jpg) |

A case foi modelada em CAD e impressa em 3D em PETG preto. A cédula entra pela fenda frontal, o botão fica na tampa junto do alto-falante e a parte eletrônica fica montada em protoboard dentro da base. Os modelos `.stl` estão em [`hardware/case/`](hardware/case).

## Hardware

| Componente | Função |
|---|---|
| ESP32-WROOM-32 (placa de desenvolvimento) | Processamento com FreeRTOS |
| 2x TCS34725 | Leitura de cor (I2C, um sensor por barramento) |
| 2 LEDs brancos + resistor de 330 Ω | Iluminação durante a leitura |
| DFPlayer Mini + microSD + alto-falante | Mensagens de voz |
| Buzzer | Alertas e alternativa ao áudio |
| Botão | Inicia a leitura e acorda do deep sleep |
| Fonte 5 V (USB-C) + TP4056 com proteção + bateria 18650 + MT3608 (5 V) | Alimentação com bateria de reserva |
| Divisor 100 kΩ + 100 kΩ | Leitura da tensão da bateria |

### Ligações

| Sinal | Pino do ESP32 |
|---|---|
| TCS34725 nº 1 (Wire) | SDA 21, SCL 22 |
| TCS34725 nº 2 (Wire1) | SDA 25, SCL 26 |
| LED 1 / LED 2 (PWM) | 4 / 27 |
| Botão (para o GND, pull-up interno) | 33 |
| Buzzer | 13 |
| DFPlayer (UART2) | RX 16, TX 17 |
| Divisor da bateria (ADC) | 34 |
| Alimentação 5 V do MT3608 | VIN |

![Diagrama de conexões](docs/img/hardware.png)

> O botão precisa estar em um pino RTC (como o GPIO33) para acordar o ESP32 do deep sleep. Todos os pinos estão em [`include/pinout.h`](include/pinout.h).

## Arquitetura do firmware

O código é dividido em camadas. Cada camada só conhece as que estão abaixo dela.

```mermaid
flowchart TD
    APP["<b>Aplicação</b> (src/app)<br/>6 tasks do FreeRTOS, console, voz, sistema"]
    CORE["<b>CORE</b> (lib/core_*)<br/>lógica pura: mediana, HSV, classificador<br/>sem Arduino, testável no PC"]
    HAL["<b>HAL</b> (lib/hal_*)<br/>drivers: sensores de cor, áudio, energia"]
    EXT["Bibliotecas externas e Arduino-ESP32<br/>Adafruit TCS34725, DFRobotDFPlayerMini, FreeRTOS"]
    APP --> CORE
    APP --> HAL
    HAL --> EXT
```

- **CORE** não depende de hardware. Por isso, roda nos testes unitários no computador.
- **HAL** esconde os detalhes de cada periférico. A aplicação chama `cor::adquirir()` sem saber como o TCS34725 funciona.
- **Aplicação** liga tudo: decide quando ler, o que anunciar e quando dormir.

### Tasks

| Task | Arquivo | Função | Prioridade | Core |
|---|---|---|---|---|
| `TaskBotao` | `task_botao.cpp` | Varre o botão a cada 10 ms com debounce | 3 | 1 |
| `TaskLeitura` | `task_leitura.cpp` | Aquisição dos sensores e mediana | 2 | 1 |
| `TaskProcessa` | `task_processamento.cpp` | Verifica fenda vazia e saturação | 2 | 1 |
| `TaskCalcHSB` | `task_calc_hsb.cpp` | Converte para HSV e classifica a cédula | 2 | 1 |
| `TaskDiagnostico` | `task_diagnostico.cpp` | Testa sensores e DFPlayer a cada 30 s | 1 | 0 |
| `TaskEnergia` | `task_energia.cpp` | Bateria, inatividade e deep sleep | 1 | 0 |

```
Botao --notificacao--> Leitura --xFilaCores--> Processamento --xFilaParaHSB--> CalcHSB --> voz
```

Os periféricos são compartilhados sob o mutex `xMutexPerifericos`, acessado pela classe `Trava` (RAII), que devolve o mutex automaticamente. Os fluxogramas de cada task estão em [`docs/img/`](docs/img).

### Estrutura de pastas

```
include/
  pinout.h               mapa de pinos
  app_config.h           tempos, limites, parametros das tasks e verificacoes
  mensagens.h            catalogo de audios do cartao SD
  versao.h               versao do firmware
lib/
  core_estatistica/      mediana
  core_classificador/    RGB -> HSV e tabela de calibracao
  hal_cor/               sensores TCS34725 e LEDs
  hal_audio/             DFPlayer e buzzer
  hal_energia/           bateria, NVS e deep sleep
src/
  main.cpp               monta o sistema (composition root)
  app/
    console              monitor serial seguro entre tasks
    recursos             filas, mutex, Trava e registro de atividade
    voz                  tocarMensagem (voz ou bipes)
    sistema              iniciarHardware e entrarDeepSleep
    tarefas              criarTarefas e solicitarLeitura
    task_*.cpp           uma task por arquivo
test/
  test_core/             testes unitarios da camada CORE
sd/mp3/                  audios para o cartao microSD
hardware/case/           modelos 3D da case (.stl)
docs/
  img/                   logo, diagramas, fluxogramas e demo
  fotos/                 fotos do prototipo
  video/                 video do funcionamento
```

## Compilar e gravar

Requer [PlatformIO](https://platformio.org/) (extensão do VS Code ou linha de comando). As bibliotecas são baixadas automaticamente, nas versões fixadas no `platformio.ini`.

```bash
pio run                 # compila
pio run -t upload       # grava no ESP32
pio device monitor      # monitor serial (115200)
```

Ao ligar, o monitor serial mostra a versão gravada, por exemplo `VCash v1.0.0 (compilado em ...)`.

## Testes unitários

A camada CORE tem testes com o framework Unity, em `test/test_core/`.

```bash
pio test -e esp32doit-devkit-v1   # roda os testes na placa
pio test -e native                # roda os testes no computador (requer gcc)
```

## Configuração

Todos os parâmetros ajustáveis ficam em [`include/app_config.h`](include/app_config.h): número de amostras, limites de bateria, tempo de inatividade, volume, prioridades das tasks etc. Valores inválidos são barrados na compilação por `static_assert`, com uma mensagem explicando o motivo.

## Cartão microSD

Copie a pasta `sd/mp3` para a raiz do cartão. O firmware toca os arquivos pelo número.

| Arquivo | Mensagem |
|---|---|
| 0001 – 0005 | 2, 5, 10, 20 e 100 reais |
| 0006 | Não consegui identificar |
| 0007 | Boas-vindas |
| 0008 | 50 reais |
| 0009 | 200 reais |
| 0010 | Nenhuma nota detectada |
| 0011 | Bateria fraca |
| 0012 | Bateria descarregada |

Os arquivos 0010 a 0012 ainda precisam ser gravados. Sem eles, o DFPlayer não toca nada nessas situações.

## Calibração

As faixas de reconhecimento estão na tabela `TABELA` de [`lib/core_classificador/core_classificador.cpp`](lib/core_classificador/core_classificador.cpp). Elas foram levantadas com 50 inserções de cada cédula, observando H, S e C no monitor serial. As faixas dependem da geometria da case e do brilho dos LEDs: qualquer mudança nesses itens exige recalibrar. A cédula de R$ 200,00 ainda não foi calibrada.

## Histórico de versões

Veja o [CHANGELOG](CHANGELOG.md).

## Autores

- Átila Oliveira Moura
- Assis Paiva Neto

Orientação: Profa. Jermana Lopes de Moraes
