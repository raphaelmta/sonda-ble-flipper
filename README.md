# Sonda BLE

Aplicativo para Flipper Zero que faz inventário de anúncios Bluetooth Low Energy e leitura GATT seletiva em aparelhos próprios, com relatório local que não guarda MAC, nome nem valor lido.

O Flipper de fábrica só atua como periférico BLE. A Sonda BLE precisa de um firmware Momentum com a pilha de rádio completa e um pequeno patch que expõe varredura e comandos HCI; este repositório traz o app, o patch, o script de build, os testes e a ferramenta de análise do relatório.

> **Uso autorizado.** Use somente em aparelhos seus, identificados fisicamente, ou com autorização escrita do dono. A varredura enxerga anunciantes de terceiros por acaso: não conecte nem salve relatório deles. Nenhum anúncio, UUID, RSSI ou propriedade GATT confirma vulnerabilidade por si só.

## O que faz e o que não faz

| Faz | Não faz |
|---|---|
| Escuta anúncios BLE legados (modo passivo) | Anúncios estendidos e Bluetooth Classic |
| Envia `SCAN_REQ` e recebe resposta de scan (modo ativo) | Pareamento, passkey ou bonding |
| Conecta a **um** alvo confirmado na tela | Conexão automática |
| Descobre serviços e características | Escrita em característica ou descritor |
| Lê **uma** característica por vez | Notificações, indicações e leitura em massa |
| Salva relatório JSONL sem identificadores | Gravar MAC, nome, dados de fabricante ou valor bruto |

As rotas de escrita, pareamento e notificação do projeto de origem foram removidas, e `test/test_safety.py` falha se voltarem ao código.

## Requisitos

- Flipper Zero (alvo `f7`) com cartão SD.
- Firmware [Momentum](https://github.com/Next-Flip/Momentum-Firmware) no commit `d3f89dfe2ef6b01839201598e9be1590cba80322`, com o patch deste repositório e pilha de rádio `ble_full`. O app chama funções que só existem nesse firmware (API 87.2); não o execute em firmware diferente.
- Computador com Linux ou macOS, `bash`, `git`, `python3` e um compilador C (`cc`).
- Cerca de 4 GB de disco e acesso à internet no primeiro build, para o checkout do Momentum, seus submódulos e a toolchain que o `fbt` baixa.

## Estrutura

```
flipper/                 código do app (FAP ble_scanner, nome "Sonda BLE")
firmware/build.sh        baixa o Momentum, aplica o patch e compila; nunca grava no aparelho
firmware/patches/        momentum-ble-scan.patch
firmware/ob_full.data    option bytes usados no pacote com a pilha completa
firmware/vendor/         checkout e build do firmware (gerado, fora do Git)
tools/test.sh            testes da lógica do app compilados no computador
tools/analyze.py         classifica um relatório contra a política do dono
tools/screenshots/       mocks do SDK usados pelos testes; renderizador herdado da origem
test/                    testes Python e protocolo de bancada
```

## Build

```sh
./firmware/build.sh build      # firmware + app (padrão)
./firmware/build.sh firmware   # só o pacote de atualização
./firmware/build.sh ble-app    # só o app
```

O script faz o checkout do Momentum em `firmware/vendor/momentum` no commit fixado, aplica `firmware/patches/momentum-ble-scan.patch` (só se ainda não estiver aplicado), liga `flipper/` em `applications_user/ble_scanner` e chama o `fbt` com `COPRO_STACK_TYPE=ble_full`. Ele não contém nenhum comando de gravação, DFU ou USB.

Saídas:

| Artefato | Caminho |
|---|---|
| Pacote de atualização | `firmware/vendor/momentum/dist/f7-C/f7-update-mntm-HEAD-d3f89dfe/` e o `.tgz` ao lado |
| App | `firmware/vendor/momentum/build/f7-firmware-C/.extapps/ble_scanner.fap` |

O alvo `nfc-app` só existe quando há um app irmão em `../sonda-nfc/flipper`; neste repositório sozinho ele não é usado e o `build` o ignora.

### O que o patch muda no firmware

- `gap.c`: com a pilha completa, o GAP é iniciado também nos papéis observador e central (a pilha leve só aceita periférico).
- `furi_hal_bt`: três funções novas, `furi_hal_bt_start_scan`, `furi_hal_bt_stop_scan` e `furi_hal_bt_hci_command`.
- `api_symbols.csv`: exporta as três funções e sobe a API de 87.1 para 87.2.

## Instalação

A instalação é manual e separada do build. Trocar firmware e pilha de rádio tem risco: faça backup antes (qFlipper → *Backup*) e guarde o pacote do firmware atual para poder voltar.

1. Instale o pacote de atualização gerado, por exemplo com o qFlipper em *Install from file* apontando para o `.tgz` de `dist/f7-C/`. O pacote inclui a pilha de rádio completa.
2. Copie `ble_scanner.fap` para `/ext/apps/Bluetooth/` no cartão SD.
3. No CLI do Flipper, rode `device_info` e confirme `firmware_api_minor: 2`, `radio_alive: true` e `radio_stack_type: 1`.
4. Só então abra **Apps → Bluetooth → Sonda BLE**.

Para desfazer, instale novamente um pacote oficial ou do Momentum; ele restaura a pilha de rádio padrão.

## Uso

### Modos de varredura

Ao abrir, escolha **Passive** (pré-selecionado) ou **Active** e pressione OK. A escolha vale até sair do app.

- **Passive** apenas escuta.
- **Active** envia `SCAN_REQ` aos anunciantes legados próximos e pode receber nome e outros metadados na resposta. Alcança também terceiros que estejam por perto.

Se o Bluetooth normal do Flipper estiver ligado, a Sonda pede outro OK para usar o rádio. Durante a varredura a publicidade Bluetooth do Flipper fica pausada e um telefone conectado a ele pode cair; ao sair, a publicidade anterior é restaurada. A configuração Bluetooth salva não muda. Se a varredura falhar, a tela mostra o código e OK tenta de novo no mesmo modo; não há repetição automática.

### Telas e teclas

| Tela | Teclas |
|---|---|
| Modo | ↑/↓ alterna Passive/Active, OK inicia, Voltar sai |
| Lista | ↑/↓ seleciona, OK abre detalhes, ← ajuda, Voltar sai |
| Detalhes (3 páginas) | ↑/↓ troca página, OK pede conexão, **segurar OK** pede para salvar relatório, ← ajuda |
| Confirmação de conexão | OK conecta, Voltar cancela |
| Serviços | ↑/↓ seleciona, OK lista características, Voltar desconecta e retoma a varredura |
| Características | ↑/↓ seleciona, OK lê o valor (se a característica for legível) |
| Valor | OK relê ou continua uma leitura longa, **segurar OK** salva o resultado |
| Ajuda (7 páginas) | ↑/↓ troca página, qualquer outra tecla volta |

Na lista, `P` ou `A` indica o modo, `rsp` conta respostas de scan recebidas e `l` mostra perdas internas ou eventos malformados. Nos detalhes, `rsp:Y` indica resposta de scan daquele anunciante; `rsp:N` não prova que o aparelho é seguro nem que não responde.

A conexão só acontece se o alvo for conectável, tiver sido visto nos últimos 15 segundos e mantiver o mesmo endereço e tipo de endereço da seleção. Se a leitura esbarrar em erro ATT de autenticação ou autorização (`0x05`, `0x08`, `0x0F`), a tela mostra a barreira e o app não tenta parear nem reler.

### Limites

- Até 32 aparelhos na lista, retidos por 60 segundos; 16 serviços e 24 características por conexão; valor de até 64 bytes.
- Só anúncios BLE legados. Bluetooth ligado não significa que o aparelho esteja anunciando BLE.
- Endereço aleatório que rotaciona aparece como aparelho novo.
- `received`, `processed`, `malformed`, `dropped` e `ignored` descrevem o processamento interno; não medem perda de pacotes no ar.

## Relatório

Cada salvamento cria `/ext/apps_data/ble_scanner/report-<sessão>-<n>.jsonl` com duas linhas: a sessão e **uma** observação do alvo selecionado. Falha no cartão SD aparece na tela.

```json
{"schema":1,"type":"session","session_id":42,"scan_mode":"passivo","coverage":"anuncios_legados","fap_version":"0.2","firmware":"Momentum d3f89dfe ble_full","duration_ms":300000,"scan_status":0,"received":10,"processed":8,"scan_responses":0,"malformed":1,"dropped":1,"ignored":0,"evicted":0}
{"schema":1,"type":"observation","session_id":42,"device_id":"selected-1","source":"gatt_read","uuid":"180F","rssi":-60,"connectable":true,"scan_response":false,"address_type":"random","read_attempted":true,"read_ok":true,"unpaired":true,"att_error":0,"value_len":8,"truncated":false,"status":"inconclusivo","reason":"...","confirmed":false}
```

O relatório não contém MAC, nome, dados de fabricante nem o valor lido, só o tamanho dele. `selected-1` vale apenas dentro daquele arquivo. `confirmed` é sempre `false`, e uma leitura sem política do dono sai como `inconclusivo` mesmo que a característica seja legível.

Mesmo sem identificadores diretos, trate relatórios como dado seu: não os publique. O `.gitignore` já exclui `*.jsonl`, `policy*.json` e a pasta `local/`.

## Análise no computador

Para avaliar uma leitura, escreva uma política local, fora do Git, por exemplo em `local/policy.json`:

```json
{"session_id": 42, "devices": {"selected-1": {"uuid": "180F", "sensitive_declared": true, "auth_required": true}}}
```

Use o `session_id` e o UUID reais do relatório e marque os dois campos como verdadeiros **somente** quando o aparelho de fato deveria exigir autenticação para aquele dado sensível. Depois:

```sh
python3 tools/analyze.py report.jsonl --policy local/policy.json
```

| Status | Significado |
|---|---|
| `observacao` | Inventário sem leitura, ou barreira ATT de autenticação/autorização observada |
| `inconclusivo` | Leitura falhou, veio vazia ou truncada, ou não há política aplicável |
| `candidato` | A política exige autenticação para dado sensível e a leitura sem pareamento funcionou |

A ferramenta nunca devolve `confirmado`. Para confirmar um candidato, registre a política esperada, repita em condição controlada e descreva o impacto sem publicar o dado.

## Testes

```sh
./tools/test.sh                         # lógica do app em C, compilada contra mocks do SDK
python3 -m unittest discover -s test    # análise, proveniência e travas de segurança
```

Nenhum dos dois precisa do Flipper nem do checkout do firmware. O teste com hardware segue `test/bench-protocol.md`; sem Flipper conectado e alvos próprios identificados, a etapa fica pendente, não aprovada.

`tools/screenshots/render.sh` e `shots.c` vieram do projeto de origem e ainda não foram adaptados a este layout; hoje não compilam. Os mocks em `tools/screenshots/mock/` são os usados por `tools/test.sh`.

## Origem e licença

Derivado de [elhenro/flipper-ble-scanner](https://github.com/elhenro/flipper-ble-scanner), commit `1d2564a20b09ae26bd4d435304de55bf24fab3f1`. Detalhes de proveniência e das modificações em [SOURCE.md](SOURCE.md).

Licença GPL-3.0, texto completo em [LICENSE](LICENSE). O firmware Momentum baixado pelo build tem licença própria e não é redistribuído aqui.
