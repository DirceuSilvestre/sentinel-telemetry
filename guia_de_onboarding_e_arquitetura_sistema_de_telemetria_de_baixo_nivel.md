# 📘 Plano Diretor de Engenharia: Projeto Sentinel-Telemetry

**De:** Principal Software Engineer (Mentor)

**Para:** Software Engineering Intern (Futuro Substituto)

**Objetivo:** Construir um daemon (serviço em segundo plano) ultraleve para interceptação de eventos de jogos em tempo real, cálculo de KPIs e persistência analítica de alta performance.

## 1. Decisões de Arquitetura (O "Porquê" antes do "Como")

Na engenharia de software de alto nível (Big Techs, HFTs, Indústria Aeroespacial e Game Engines), **não escolhemos ferramentas por gosto, mas por restrições físicas do hardware e do Sistema Operacional (SO)**.

### 1.1. C vs. Python: Qual escolher?

Para cumprir a **Regra 2** (consumo próximo a zero de CPU e RAM enquanto aguarda o jogo abrir) e a **Regra 3** (interceptação em tempo real sem causar *stuttering* ou queda de FPS no jogo), a decisão técnica é **híbrida com núcleo em C (C17/C23)**, ou **100% C** para o coletor (Daemon).

* **Por que NÃO usar Python no coletor?** O interpretador Python possui o *Global Interpreter Lock* (GIL), coleta de lixo (*Garbage Collector*) não-determinística (que causa micro-travamentos) e consome \~15MB a 30MB de RAM apenas para iniciar um "Hello World". Além disso, ler memória de outros processos ou interceptar chamadas de sistema (*syscalls*) em Python exige bibliotecas C por baixo dos panos (`ctypes`), adicionando camadas de latência.

* **Por que C é o padrão-ouro aqui?** Em C, temos controle determinístico da memória (Stack vs. Heap), zero *overhead* de *runtime* (um binário bem escrito em C consome menos de **1.5 MB de RAM** e **0.0% de CPU** em estado ocioso) e acesso direto às APIs nativas do Sistema Operacional (Win32 API no Windows ou `/proc` e `ptrace`/eBPF no Linux).

* **Onde entra o Python?** O Python será nosso **Motor Analítico Offline**. Depois que o C capturar e salvar os dados de forma ultrarrápida, usaremos Python (Pandas/Polars/DuckDB) para gerar relatórios complexos e gráficos, sem impactar o jogo.

### 1.2. Debate de Engenharia: Qual o melhor formato de arquivo para salvar os dados?

Você pediu para debatermos o melhor formato visando **armazenamento** e **análise**. Na engenharia de dados moderna, dividimos isso em **Hot Path** (escrita rápida durante o jogo) e **Cold/Analytics Path** (leitura e análise histórica).

| Formato | Tipo | Prós | Contras | Veredito do Arquiteto | 
| ----- | ----- | ----- | ----- | ----- | 
| **JSON / CSV** | Texto Plano | Legível por humanos, fácil de depurar. | Lento para parsear, ocupa muito disco, não tem tipagem forte (tudo vira texto), péssimo para comparar KPIs históricos rapidamente. | **Rejeitado** para produção (usaremos apenas para logs de erro). | 
| **Apache Parquet** | Colunar Binário | Compressão absurda, padrão ouro para Big Data e análise (Spark, DuckDB). | Imutável (não dá para dar `append` linha a linha facilmente enquanto o jogo roda; exige reescrever o bloco). | **Excelente para arquivo morto**, ruim para escrita em tempo real. | 
| **SQLite (Modo WAL)** | Banco Relacional Embarcado | Arquivo único (`.db`), escrito em C nativo, suporta transações ACID (se o PC desligar da tomada, você não perde os dados da partida), consultas SQL ultrarrápidas para calcular KPIs da partida anterior. | Ligeiramente maior que Parquet puro em escala de terabytes (irrisório para o nosso caso). | **VENCEDOR ABSOLUTO.** | 

> **Conceito Avançado — SQLite em modo WAL (*Write-Ahead Logging*):**
>
> Ao configurar `PRAGMA journal_mode=WAL;`, o SQLite não trava o arquivo principal durante a escrita. Ele anexa as mudanças em um arquivo temporário sequencial (`.wal`), garantindo latência de microssegundos para o nosso coletor em C, enquanto permite que outro programa leia os dados simultaneamente!

## 2. Arquitetura do Sistema (Visão Ponta a Ponta)

Nosso sistema funcionará como uma **Máquina de Estados Finitos (FSM - Finite State Machine)** orientada a eventos. Nunca usaremos `while(true)` sem bloqueio (que frita a CPU a 100%).

```
[ESTADO 1: IDLE / VIGILÂNCIA] (Consumo: ~0% CPU, < 2MB RAM)
   │  O SO notifica nosso processo via Evento do Kernel quando o jogo abre.
   ▼
[ESTADO 2: ATTACH / HOOK]
   │  Conecta ao processo do jogo, inicia o relógio monotônico de alta precisão
   │  e registra: Data, Hora e Período do dia [Manhã, Tarde, Noite, Madrugada].
   ▼
[ESTADO 3: TELEMETRIA ATIVA] (Loop de captura leve)
   │  Intercepta eventos de memória/rede/logs do jogo:
   │  - Disparo efetuado (Arma X)
   │  - Abate confirmado (Kill com Arma X)
   │  - Morte sofrida (Death)
   ▼
[ESTADO 4: PERSISTÊNCIA & KPI ENGINE] (Ao fechar o jogo ou fim de partida)
      Calcula K/D Ratio, Precisão, Delta vs. Partida Anterior e grava no SQLite.
      Retorna ao ESTADO 1.


```

## 3. Como funciona a Interceptação de Dados? (Estado da Arte)

Para capturar `kills`, `deaths`, `arma` e `tiros`, existem **3 vetores de engenharia** possíveis, do mais seguro ao mais profundo. Como seu mentor, preciso que você conheça os três:

1. **Vetor A — Parsing de Log / GSI (*Game State Integration*):** Jogos modernos (como CS2, Dota 2, Valorant via APIs locais, ou logs de engine como Unreal/Unity) emitem eventos em um socket HTTP local ou arquivo de log em tempo real. É 100% seguro contra sistemas Anti-Cheat (Vanguard, EAC, VAC).

2. **Vetor B — Leitura de Memória Virtual (`ReadProcessMemory` no Windows / `process_vm_readv` no Linux):** Localizamos os endereços de memória (ponteiros multinível) onde o jogo guarda as variáveis `int health`, `int kills`, `int ammo`. *Nota de Engenharia: Em jogos online competitivos, ler memória diretamente pode disparar alertas de Anti-Cheat. Usamos isso apenas em jogos single-player, emuladores ou ambientes de estudo.*

3. **Vetor C — Interceptação de Pacotes de Rede (WinPcap / eBPF):** Analisa o tráfego UDP/TCP local entre o jogo e o servidor (se não estiver criptografado ou usando chaves locais).

*Para o nosso projeto ser universal e seguro contra bans, projetaremos uma **Arquitetura de Plugins (Interfaces em C)** onde o núcleo do sistema é agnóstico à fonte do dado!*

## 4. Roadmap de Aprendizado e Execução (Sprints)

Você não vai escrever tudo de uma vez. Na engenharia profissional, construímos por **camadas incrementais testáveis**. Aqui está o seu backlog inicial:

### Sprint 1: O Vigia Silencioso (Gerenciamento de Processos e SO)

* **Objetivo:** Criar um programa em C que detecta quando o executável do jogo abre e fecha, usando **zero polling ativo** (usando WMI/Event Hooks no Windows ou `netlink`/process connector no Linux).

* **Conceitos que você vai dominar:** Process IDs (PID), Handles, Chamadas de Sistema (Syscalls), Relógios Monotônicos (`CLOCK_MONOTONIC` / `QueryPerformanceCounter`) para contar o tempo jogado (`HH:MM`) sem sofrer alterações caso o relógio do Windows mude.

### Sprint 2: O Motor de Dados e KPIs (SQLite + C)

* **Objetivo:** Modelar o banco de dados relacional em C usando a biblioteca oficial `sqlite3.c` (Amalgamation) embutida direto no nosso código (zero dependências externas).

* **Conceitos que você vai dominar:** Modelagem de dados normalizada (Tabela `partidas` e Tabela `eventos_armas`), Álgebra Relacional para calcular o delta de performance (ex: *seu K/D nesta partida foi +15% maior que na anterior*), tratamento de divisão por zero (`Kills / Deaths` quando `Deaths == 0`).

### Sprint 3: O Interceptador (A Coleta em Tempo Real)

* **Objetivo:** Implementar o módulo de captura de eventos (`tiros`, `kills`, `deaths`, `arma_atual`) usando ponteiros de função (*Function Pointers*) em C para simular Orientação a Objetos e Injeção de Dependência.

* **Conceitos que você vai dominar:** Estruturas de dados em memória (Hash Maps em C para contar kills/tiros por arma em tempo $O(1)$), alocação estática de memória (evitando `malloc`/`free` durante o jogo para impedir fragmentação).

### Sprint 4: Empacotamento e Serviço em Segundo Plano

* **Objetivo:** Transformar o binário em um *Windows Service* ou *Systemd Daemon* que inicia com o computador de forma invisível.

## 5. Especificação Formal dos Dados (Data Contract)

Antes de escrevermos a primeira linha de código na próxima etapa, valide se este contrato de dados atende 100% da sua necessidade:

### 5.1. Regra de Classificação de Período do Dia

Extraída do timestamp de início da sessão (`struct tm` em C):

* **Madrugada:** `00:00` às `05:59`

* **Manhã:** `06:00` às `11:59`

* **Tarde:** `12:00` às `17:59`

* **Noite:** `18:00` às `23:59`

### 5.2. Fórmulas de KPIs e Edge Cases (Casos de Borda)

1. **K/D Ratio (**$R_{kd}$**):**

   $$
   R_{kd} = \begin{cases} \frac{\text{Kills}}{\text{Deaths}}, & \text{se } \text{Deaths} > 0 \\ \text{Kills}, & \text{se } \text{Deaths} = 0 \end{cases}
   $$

   *(Engenheiros juniores deixam o programa quebrar com `Floating Point Exception` ao dividir por zero na partida perfeita. Nós tratamos matematicamente).*

2. **Delta de Evolução (**$\Delta_{\text{KPI}}$**):**

   $$
   \Delta_{kd} = \left( \frac{R_{kd,\text{atual}} - R_{kd,\text{anterior}}}{R_{kd,\text{anterior}}} \right) \times 100
   $$