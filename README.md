# Sonda BLE

Aplicativo para Flipper Zero que faz inventário de anúncios Bluetooth Low Energy e operações GATT seletivas em aparelhos próprios: leitura individual ou em massa, escrita confirmada na tela, notificações e indicações por tempo limitado e reconexão automática a um alvo confirmado. O relatório local do alvo selecionado guarda MAC, nome, dados de fabricante, anúncios brutos e o valor GATT em hexadecimal. Versão atual do app: 0.3.

O Flipper de fábrica só atua como periférico BLE. A Sonda BLE precisa de um firmware Momentum com a pilha de rádio completa e um pequeno patch que expõe varredura e comandos HCI; este repositório traz o app, o patch, o script de build, os testes e a ferramenta de análise do relatório.

> **Uso autorizado.** Use somente em aparelhos seus, identificados fisicamente, ou com autorização escrita do dono. A varredura enxerga anunciantes de terceiros por acaso: não conecte nem salve relatório deles. Nenhum anúncio, UUID, RSSI ou propriedade GATT confirma vulnerabilidade por si só.

## O que faz e o que não faz

| Faz | Limite atual |
|---|---|
| Escuta anúncios BLE legados (modo passivo) e recebe respostas de scan (modo ativo) | Anúncios estendidos exigem uma pilha de rádio que ainda não cabe na imagem fixada do firmware |
| Conecta a **um** alvo confirmado na tela; reconecta automaticamente a perfil persistido de endereço público ou aleatório estático | Endereços privados rotativos não servem para o perfil automático |
| Descobre serviços e características; lê uma característica ou faz leitura em massa com confirmação | Pareamento, passkey e bonding ainda não estão implementados |
| Escreve em característica ou descritor com confirmação local; assina notificações e indicações por tempo limitado | Escrita e fluxo dependem das propriedades e dos descritores expostos pelo alvo |
| Salva relatório JSONL detalhado do alvo selecionado | Captura em massa ou automática de terceiros não é oferecida |
| Faz inventário Bluetooth Classic por adaptador Linux BR/EDR e lista explícita de MACs próprios | O rádio interno do Flipper não suporta Classic; ponte USB e SDP detalhado ainda faltam |

O teste `test/test_safety.py` verifica que as operações ativas exigem seleção e confirmação local do alvo e que não há coleta automática de terceiros.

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
firmware/ob_full_extended.data  option bytes da pilha estendida (build experimental)
firmware/check_layout.py recusa imagem de firmware que invade a região de rádio
firmware/vendor/         checkout e build do firmware (gerado, fora do Git)
tools/test.sh            testes da lógica do app compilados no computador
tools/analyze.py         classifica um relatório contra a política do dono
tools/classic_bridge.py  inventário Bluetooth Classic com adaptador Linux
tools/screenshots/       mocks do SDK usados pelos testes; renderizador herdado da origem
test/                    testes Python, protocolo e resultados de bancada
docs/superpowers/plans/  plano da expansão, com o que ficou pendente
```

## Build

```sh
./firmware/build.sh build      # firmware + app (padrão)
./firmware/build.sh firmware   # só o pacote de atualização
./firmware/build.sh ble-app    # só o app
```

O build padrão permanece em `ble_full` e compila o firmware com `COMPACT=1 DEBUG=0`. `SONDA_EXTENDED=1 ./firmware/build.sh firmware` é experimental e falha antes de empacotar: o script compila a imagem, `firmware/check_layout.py` compara o tamanho dela com o início da região de rádio `full_extended` (0x080C5000) e a imagem Momentum fixada excede esse início em 31.892 bytes. Não instale pacote estendido gerado por outra rota sem resolver esse layout e validar em bancada.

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
- `commandline.scons` e `furi_hal_bt`: aceitam o tipo de pilha `ble_full_ext_adv` e o tratam como pilha completa (`FuriHalBtStackFullExtended`). Isso só prepara o build experimental; o pacote estendido ainda não é gerado.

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
| Detalhes (3 páginas) | ↑/↓ troca página, OK pede conexão, → pede perfil de conexão automática, **segurar OK** pede para salvar relatório, ← ajuda |
| Confirmação de conexão | OK conecta, Voltar cancela |
| Confirmação automática | OK salva o MAC/tipo escolhido como perfil; Voltar cancela |
| Serviços | ↑/↓ seleciona, OK lista características, → confirma leitura em massa, Voltar desconecta e retoma a varredura |
| Características | ↑/↓ seleciona, OK lê o valor (se a característica for legível) |
| Valor | OK relê ou continua uma leitura longa, → abre ações, **segurar OK** salva o resultado |
| Ações | ↑/↓ escolhe entre escrita com resposta, escrita sem resposta, descritor, notificação, indicação ou desligar fluxo; OK segue se a característica oferecer a operação |
| Descritores | ↑/↓ seleciona um descritor descoberto, OK abre a edição |
| Edição hexadecimal | ←/→ move o dígito, ↑/↓ altera, segurar ↑/↓ muda o comprimento, segurar OK abre a confirmação |
| Confirmação de escrita | Mostra handle e bytes; OK envia, Voltar retorna à edição |
| Leitura em massa | OK confirma o alvo; durante a coleta, Voltar cancela, desconecta e retoma a varredura |
| Ajuda (7 páginas) | ↑/↓ troca página, qualquer outra tecla volta |

Na lista, `P` ou `A` indica o modo, `rsp` conta respostas de scan recebidas e `l` mostra perdas internas ou eventos malformados. Nos detalhes, `rsp:Y` indica resposta de scan daquele anunciante; `rsp:N` não prova que o aparelho é seguro nem que não responde.

A conexão só acontece se o alvo for conectável, tiver sido visto nos últimos 15 segundos e mantiver o mesmo endereço e tipo de endereço da seleção. Se a leitura esbarrar em erro ATT de autenticação ou autorização (`0x05`, `0x08`, `0x0F`), a tela mostra a barreira e o app não tenta parear nem reler.

Para reconexão automática, pressione → nos detalhes e confirme o MAC e o tipo na tela. O perfil só aceita endereço público ou aleatório estático; endereço privado rotativo é rejeitado. A sonda salva o perfil em `/ext/apps_data/ble_scanner/auto-target.bin`, conecta apenas quando esse mesmo alvo conectável foi visto há no máximo 15 segundos, espera 5 e depois 10 segundos entre tentativas falhas e desativa o perfil na terceira falha. Segure → na lista ou pressione Voltar na conexão automática para desativar. O perfil não inicia pareamento nem escrita.

A escrita exige confirmação local dos bytes e do handle. O limite atual é 20 bytes, correspondente ao MTU ATT padrão. A escrita sem resposta confirma somente que o comando HCI foi aceito, não que o alvo aplicou o valor. A assinatura de notificações ou indicações usa o CCCD descoberto, guarda até 64 eventos em memória, com até 32 bytes de cada um, e se encerra após 30 segundos; ao voltar da tela de valor, a sonda solicita desligar o CCCD. O relatório manual guarda a última amostra do fluxo e o total de eventos perdidos. O valor anterior do CCCD ainda não é restaurado.

A leitura em massa exige confirmação na tela de serviços. Ela percorre serviços e características descobertos, lê somente as que anunciam a propriedade `READ`, continua valores longos até 512 bytes e salva cada resultado, inclusive erros, em um arquivo JSONL individual com o mesmo `session_id`. Para após 128 observações, falha de SD, desconexão, cancelamento ou timeout (10 segundos por item, 20 minutos no total). Não inicia pareamento diante de erro ATT.

### Limites

- Até 32 aparelhos na lista, retidos por 60 segundos; 16 serviços, 24 características por serviço e 16 descritores por característica; valor lido de até 512 bytes, escrita de até 20 bytes.
- Fluxo de notificação ou indicação: 64 eventos de até 32 bytes, 30 segundos. Leitura em massa: 128 observações.
- Só anúncios BLE legados. Bluetooth ligado não significa que o aparelho esteja anunciando BLE.
- Endereço aleatório que rotaciona aparece como aparelho novo.
- Pareamento, bonding e passkey ainda dependem de implementação e validação; esta versão não os inicia.
- Um telefone já pareado ao Bluetooth normal do Flipper pode tentar criptografar a conexão iniciada pela Sonda com a chave daquele vínculo. Na bancada, o Galaxy encerrou essa conexão com erro MIC `0x3D`; depois de remover o bond no telefone, a leitura GATT funcionou. Remover o bond exige parear novamente o aplicativo normal do Flipper.
- `received`, `processed`, `malformed`, `dropped` e `ignored` descrevem o processamento interno; não medem perda de pacotes no ar.

## Relatório

Cada salvamento cria `/ext/apps_data/ble_scanner/report-<sessão>-<n>.jsonl` (sessão em hexadecimal, `n` sequencial) com duas linhas: a sessão e **uma** observação do alvo selecionado. A leitura em massa gera um arquivo desses por característica lida. Falha no cartão SD aparece na tela. O esquema atual é `2`; `tools/analyze.py` também lê relatórios antigos de esquema `1`.

```json
{"schema":2,"type":"session","session_id":42,"scan_mode":"passivo","coverage":"anuncios_legados","fap_version":"0.3","firmware":"Momentum d3f89dfe ble_full","duration_ms":61000,"scan_status":0,"received":10,"processed":8,"scan_responses":0,"malformed":1,"dropped":1,"ignored":0,"evicted":0}
{"schema":2,"type":"observation","transport":"ble","collector":"flipper","session_id":42,"device_id":"selected-1","source":"gatt_read","uuid":"Battery Level","address":"AA:BB:CC:DD:EE:FF","address_type_raw":0,"name":"Sensor","name_source":"advertisement","manufacturer_id":76,"manufacturer_data_hex":"0102","manufacturer_truncated":false,"ad_data_hex":"020106","scan_response_data_hex":"","value_hex":"64","value_handle":18,"write_attempted":false,"write_done":false,"write_confirmed":false,"write_without_response":false,"event_tick":0,"stream_dropped":0,"indication":false,"security":"unpaired","rssi":-58,"connectable":true,"scan_response":false,"address_type":"public","read_attempted":true,"read_ok":true,"unpaired":true,"att_error":0,"error_code":0,"error_source":"none","value_len":1,"truncated":false,"status":"inconclusivo","reason":"Readable value; owner policy and sensitivity not established","confirmed":false}
```

O relatório contém identificadores e valores do alvo selecionado; trate-o como dado sensível. `selected-1` vale apenas dentro daquele arquivo. Valores binários são hexadecimais e o relatório marca truncamento quando houver. `confirmed` é sempre `false`, e uma leitura sem política do dono sai como `inconclusivo` mesmo que a característica seja legível.

Campos da observação que dependem da operação:

| Campo | Conteúdo |
|---|---|
| `source` | `advertisement`, `gatt_read`, `gatt_write`, `descriptor_write`, `notification` ou `indication` |
| `uuid` | Nome conhecido da característica (`Battery Level`), `0x` e quatro dígitos para UUID de 16 bits sem nome, ou os quatro primeiros bytes seguidos de `..` para UUID de 128 bits. Sem operação GATT, o primeiro UUID de serviço anunciado, com quatro dígitos |
| `value_hex`, `value_len`, `value_handle` | Valor lido, bytes enviados na escrita ou última amostra do fluxo, com o handle correspondente. `value_len` é o comprimento original; `truncated` indica que `value_hex` traz menos que isso |
| `write_attempted`, `write_done`, `write_confirmed`, `write_without_response` | Estado da escrita. `write_confirmed` só é verdadeiro quando o alvo respondeu à escrita com resposta |
| `event_tick`, `indication`, `stream_dropped` | Instante da última amostra do fluxo, se era indicação e quantos eventos a fila descartou |
| `name_source` | `gatt` quando o nome veio da característica Device Name, `advertisement` caso contrário |
| `address_type_raw`, `address_type` | Tipo de endereço como o controlador informou e sua forma resumida (`public` ou `random`) |
| `security` | `unpaired` nesta versão, já que o app não inicia pareamento |

`error_source` distingue `att`, `stack`, `hci`, `app` e `none`; `error_code` guarda o código nessa origem. `att_error` só é preenchido quando a resposta veio do protocolo ATT. Relatórios produzidos por versões anteriores do FAP podem ter um status da pilha ST indevidamente registrado em `att_error`.

Como contêm identificadores e valores, mantenha os relatórios locais e não os publique. O `.gitignore` já exclui `*.jsonl`, `policy*.json` e a pasta `local/`.

### Inventário Bluetooth Classic no Linux

O rádio interno do Flipper não opera BR/EDR. Para gerar um inventário Classic separado com um adaptador Linux compatível, use MACs próprios explícitos:

```sh
python3 tools/classic_bridge.py --adapter 0 --allow AA:BB:CC:DD:EE:FF --duration 10 --output local/classic.jsonl
```

O coletor consulta o BlueZ, faz inquiry BR/EDR e registra apenas os MACs permitidos, com nome, classe e UUIDs visíveis. Não pareia nem conecta. A ponte USB para mostrar esses resultados no Flipper e o SDP detalhado ainda não estão implementados.

## Análise no computador

Para avaliar uma leitura, escreva uma política local, fora do Git, por exemplo em `local/policy.json`:

```json
{"session_id": 42, "devices": {"selected-1": {"uuid": "180F", "sensitive_declared": true, "auth_required": true}}}
```

Use o `session_id` e o campo `uuid` exatamente como aparecem no relatório e marque os dois campos como verdadeiros **somente** quando o aparelho de fato deveria exigir autenticação para aquele dado sensível. Depois:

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

Nenhum dos dois precisa do Flipper nem do checkout do firmware. Os testes em C cobrem anúncios, teclas e telas, eventos GATT, escrita, perfil automático, fila e núcleo de varredura e relatório; os testes Python cobrem a análise, o coletor Classic, a checagem de layout do firmware, a proveniência e as travas de segurança. O teste com hardware segue `test/bench-protocol.md`. Os resultados com Flipper e Galaxy próprios em 2026-12-03 estão em [test/bench-results-2026-12-03.md](test/bench-results-2026-12-03.md); recepção de indicações, anúncios estendidos, pareamento e Classic ainda carecem de validação ou suporte no hardware atual.

`tools/screenshots/render.sh` e `shots.c` vieram do projeto de origem e ainda não foram adaptados a este layout; hoje não compilam. Os mocks em `tools/screenshots/mock/` são os usados por `tools/test.sh`.

## Origem e licença

Derivado de [elhenro/flipper-ble-scanner](https://github.com/elhenro/flipper-ble-scanner), commit `1d2564a20b09ae26bd4d435304de55bf24fab3f1`. Detalhes de proveniência e das modificações em [SOURCE.md](SOURCE.md).

Licença GPL-3.0, texto completo em [LICENSE](LICENSE). O firmware Momentum baixado pelo build tem licença própria e não é redistribuído aqui.
