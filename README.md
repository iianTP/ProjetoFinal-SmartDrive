# SmartDrive

**Sistema Inteligente de Monitoramento Veicular Multissensorial**

![Linguagem](https://img.shields.io/badge/Linguagem-C-00599C?logo=c&logoColor=white)
![Plataforma](https://img.shields.io/badge/Plataforma-STM32L476RG-03234B?logo=stmicroelectronics&logoColor=white)
![IDE](https://img.shields.io/badge/IDE-STM32CubeIDE-03234B)
![Comunicação](https://img.shields.io/badge/Comunicação-I2C%20%7C%20UART-147C95)

## Sobre o projeto

O **SmartDrive** é um protótipo de sistema embarcado desenvolvido para a disciplina de Sistemas Embarcados do curso de Engenharia de Computação da Escola Politécnica de Pernambuco (POLI/UPE), no semestre 2026.2.

O projeto integra sensores de posicionamento, movimento angular e grandezas ambientais em uma placa **STM32 NUCLEO-L476RG**. Os dados são processados pelo firmware, apresentados em um display OLED e transmitidos periodicamente a um computador por comunicação serial.

A arquitetura emprega um escalonador cooperativo baseado em temporizadores, recepção assíncrona do GPS e separação de responsabilidades entre os módulos do firmware.

## Funcionalidades

- Aquisição de coordenadas geográficas, velocidade, horário UTC e informações sobre o posicionamento GPS.
- Interpretação de sentenças NMEA RMC e GGA, com validação de checksum e detecção de perda de comunicação.
- Monitoramento da velocidade angular nos três eixos, com calibração de bias e filtragem digital.
- Aquisição de luminosidade, temperatura e posição do potenciômetro por meio do módulo PCF8591.
- Interface gráfica OLED com três telas e navegação pelo botão B1, com tratamento de debounce.
- Avaliação periódica de eventos anormais e gerenciamento de alertas.
- Transmissão periódica de telemetria pela interface serial do ST-LINK.
- Varredura do barramento I²C durante a inicialização para identificação dos dispositivos conectados.

## Hardware

| Componente | Interface | Finalidade |
|---|---|---|
| STM32 NUCLEO-L476RG | — | Processamento e controle do sistema |
| NEO-6M | USART1 | Posicionamento e velocidade |
| L3G4200D | I²C1 | Velocidade angular em três eixos |
| PCF8591 (YL-40) | I²C1 | Conversão A/D e saída D/A |
| LDR, termistor NTC e potenciômetro | Entradas do PCF8591 | Grandezas analógicas do módulo |
| OLED SSD1315 (128 × 64) | I²C1 | Interface local |
| Botão B1 | GPIO | Navegação entre telas |
| LED LD2 | GPIO | Sinalização visual |
| ST-LINK Virtual COM Port | USART2 | Telemetria para o computador |

## Arquitetura do sistema

```mermaid
flowchart LR
    GPS[NEO-6M] -->|"USART1<br/><small>PA9 (RX) / <br/> PA10 <br/>(TX Pull-Up)</small>"| MCU[STM32L476RG]
    GYRO[L3G4200D] <-->|"I2C1<br/><small>PB8 (SCL) <br/> PB9 (SDA)</small>"| MCU
    ADC[PCF8591] <-->|"I2C1<br/><small>PB8 (SCL) <br/> PB9 (SDA)</small>"| MCU
    LDR[LDR] --> ADC
    NTC[Termistor NTC] --> ADC
    POT[Potenciômetro] --> ADC
    MCU -->|"I2C1<br/><small>PB8 (SCL) <br/> PB9 (SDA)</small>"| OLED[OLED SSD1315]
    MCU -->|USART2| PC[Computador / ST-LINK VCP]
    B1[Botão B1] -->|"GPIO<br/>PA13"| MCU
    MCU -->|"GPIO<br/>PA5"| LD2[LED LD2]
```

O barramento I²C1 é compartilhado entre o giroscópio, o conversor analógico-digital e o display. As interfaces USART1 e USART2 são independentes, separando a comunicação com o GPS da transmissão de telemetria.

### Pinagem e comunicação

| Sinal | Pino STM32 | Configuração |
|---|---|---|
| USART1 TX | PA9 | GPS RX |
| USART1 RX | PA10 | GPS TX |
| USART2 TX | PA2 | ST-LINK VCP |
| USART2 RX | PA3 | ST-LINK VCP |
| I²C1 SCL | PB8 | Clock compartilhado |
| I²C1 SDA | PB9 | Dados compartilhados |
| B1 | PC13 | Entrada do botão |
| LD2 | PA5 | Saída digital |

| Dispositivo I²C | Endereço de 7 bits |
|---|---|
| OLED SSD1315 | `0x3C` |
| PCF8591 | `0x48` |
| L3G4200D | `0x69` |

A USART1 opera a **9600 bps** e a USART2 a **115200 bps**, ambas no formato 8N1. Os endereços I²C devem ser confirmados pela varredura inicial. A HAL utiliza os endereços de 7 bits deslocados uma posição à esquerda.

> **Atenção:** confira a alimentação, os níveis lógicos e os pull-ups de cada módulo antes da montagem. O protótipo utiliza 5 V na entrada da placa adaptadora do GPS e 3,3 V nos demais módulos, com GND compartilhado; isso não significa que os sinais lógicos do GPS possam operar a 5 V.

## Arquitetura de firmware

O `main.c` concentra a inicialização dos periféricos e a coordenação das tarefas. Os módulos da aplicação são organizados por meio de arquivos de cabeçalho:

| Arquivo | Responsabilidade |
|---|---|
| `main.c` | Inicialização, varredura I²C e escalonamento |
| `app_fsm.h` | Estado da aplicação e processamento de eventos |
| `gps.h` | Recepção e interpretação dos dados GPS |
| `gyro.h` | Aquisição e processamento do giroscópio |
| `pcf8591.h` | Aquisição analógica |
| `oled.h` | Atualização das telas |
| `button.h` | Leitura e tratamento do botão |
| `telemetry.h` | Formatação e transmissão da telemetria |

### Escalonador cooperativo

O firmware utiliza `HAL_GetTick()` como referência temporal para executar as tarefas em diferentes intervalos, sem `HAL_Delay()` explícito no laço principal.

| Tarefa | Período nominal | Frequência nominal |
|---|---:|---:|
| `GPS_Update()` | A cada iteração | — |
| `Gyro_Update()` | 10 ms | 100 Hz |
| `Button_Update()` | 10 ms | 100 Hz |
| `App_ProcessEvents()` | 20 ms | 50 Hz |
| `PCF8591_Update()` | 100 ms | 10 Hz |
| `OLED_Update()` | 200 ms | 5 Hz |
| `Telemetry_Update()` | 500 ms | 2 Hz |

Exemplo extraído da lógica do laço principal:

```c
uint32_t now = HAL_GetTick();

GPS_Update();

if ((now - t_gyro) >= 10U) {
    t_gyro = now;
    Gyro_Update(&hi2c1);
}
```

Os períodos indicados são valores configurados no código. A periodicidade efetiva depende da duração das rotinas, das interrupções e das operações nos barramentos.

### Estados do GPS

A disponibilidade de comunicação e a validade do posicionamento são condições distintas. O diagrama abaixo representa o comportamento funcional descrito na documentação do projeto.

```mermaid
stateDiagram-v2
    state "SEM SINAL" as OFF
    state "SEM FIX" as NOFIX
    state "FIX VÁLIDO" as FIX
    [*] --> OFF
    OFF --> NOFIX: Mensagem íntegra sem fix válido
    OFF --> FIX: Mensagem com fix válido
    NOFIX --> FIX: Fix válido
    FIX --> NOFIX: Perda do fix
    NOFIX --> OFF: Timeout de comunicação
    FIX --> OFF: Timeout de comunicação
```

O timeout de comunicação documentado é de 2000 ms. A avaliação de alertas e a navegação do OLED são atividades independentes do estado de posicionamento.

### Interface OLED

```mermaid
stateDiagram-v2
    state "GPS" as GPS
    state "Dinâmica angular" as MOTION
    state "Sensores analógicos" as ANALOG
    [*] --> GPS
    GPS --> MOTION: B1
    MOTION --> ANALOG: B1
    ANALOG --> GPS: B1
```

As telas são atualizadas periodicamente, enquanto a leitura do botão possui sua própria temporização.

## Como executar

### Pré-requisitos

- STM32CubeIDE e suporte à placa NUCLEO-L476RG.
- Cabo USB para conexão ao ST-LINK.
- Componentes indicados na seção de hardware.
- Terminal serial, como PuTTY, Tera Term ou minicom.

### Compilação e gravação

1. Clone ou baixe este repositório.
2. Importe o projeto existente no STM32CubeIDE em **File > Import > General > Existing Projects into Workspace**.
3. Realize as conexões de hardware e confira a pinagem.
4. Conecte a NUCLEO ao computador via USB.
5. Compile o projeto em **Project > Build Project**.
6. Grave e execute o firmware na placa utilizando **Run** ou **Debug**.
7. Mantenha o giroscópio imóvel durante sua calibração inicial.

### Monitoramento serial

Abra a porta serial virtual correspondente ao ST-LINK com as seguintes configurações:

| Parâmetro | Valor |
|---|---|
| Baud rate | 115200 |
| Bits de dados | 8 |
| Paridade | Nenhuma |
| Stop bits | 1 |
| Controle de fluxo | Nenhum |

Durante a inicialização, o terminal apresenta a varredura I²C e informações de calibração. Após o início do laço principal, a rotina de telemetria é chamada a cada 500 ms nominais.

## Validação do sistema

Os principais procedimentos de demonstração e verificação são:

- Conferir a identificação dos dispositivos I²C durante a inicialização.
- Verificar o posicionamento GPS e a indicação de ausência de fix ou comunicação.
- Observar o giroscópio em repouso e durante movimentos controlados.
- Variar a luminosidade, a temperatura e o ajuste do potenciômetro.
- Alternar as três telas do OLED utilizando o botão B1.
- Verificar a sinalização de eventos e as mensagens no terminal serial.
- Avaliar o comportamento diante de falhas de comunicação e a periodicidade real das tarefas sob carga.

## Limitações e trabalhos futuros

O SmartDrive é um protótipo acadêmico, não um dispositivo veicular certificado. O giroscópio mede velocidade angular, não aceleração linear, e estimativas de ângulo por integração estão sujeitas à deriva. O LDR fornece uma indicação relativa de luminosidade sem calibração em lux.

Entre as possibilidades de evolução estão:

- Validação quantitativa dos períodos de aquisição, jitter e limiares de alerta.
- Integração de um acelerômetro e técnicas de fusão sensorial.
- Registro histórico de telemetria em cartão microSD.
- Comunicação sem fio para monitoramento remoto.
- Migração para uma arquitetura baseada em FreeRTOS.

## Equipe

| Integrantes |
|---|
| Ian Teixeira |
| Jean Felipe |
| Márcio Medeiros |

**Disciplina:** Sistemas Embarcados  
**Professor:** José Paulo G. de Oliveira  
**Curso:** Engenharia de Computação  
**Instituição:** Escola Politécnica de Pernambuco — Universidade de Pernambuco (POLI/UPE)  
**Semestre:** 2026.2

## Referências técnicas

- STMicroelectronics — STM32L476RG, RM0351 e manual das placas NUCLEO-64.
- STMicroelectronics — L3G4200D Datasheet.
- NXP Semiconductors — PCF8591 Product Data Sheet.
- u-blox — NEO-6 Data Sheet e documentação de protocolo.
- NMEA 0183 — Especificação de comunicação e estrutura das sentenças.
- Enunciado do Projeto Final DCExt Sistemas Embarcados 2026.2 — SmartDrive.
