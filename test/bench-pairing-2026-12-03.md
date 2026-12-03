# Pareamento BLE — bancada de 03/12/2026

## Equipamentos e versões

- Flipper Zero no USB, Momentum `d3f89dfe` com patch deste repositório, API `87.3`, rádio vivo e pilha `ble_full` (`radio_stack_type: 1`). Atualização instalada pelo pacote `sonda-pair-87.3`; FAP Sonda BLE `0.5` copiado para o SD.
- Telefone Android próprio com nRF Connect, anúncio conectável **Legacy** com nome local e servidor GATT de exemplo. A ponte Marauder USB confirmou o mesmo nome, o endereço BLE aleatório no momento da seleção e flags Legacy/Connectable. O MAC Bluetooth nas configurações do telefone é outro identificador e não foi usado para seleção.
- Backup integral de `/int` e da base `/int/.bt.keys` feito antes do teste em `local/backup/` (fora do Git). Pacotes de retorno API 87.2 e FAP correspondente guardados na mesma pasta.

## Resultados observados

| Etapa | Resultado |
|---|---|
| Atualização e abertura do FAP | `device_info`: API `87.3`, `radio_alive: true`, `radio_stack_type: 1`; tela de modo e varredura abriram. |
| Descoberta e seleção | O nome do telefone Android apareceu no Flipper. A lista ordenada por RSSI oscilava durante a seleção; a ordenação estável por endereço resolveu a escolha. A tela de detalhe mostrou o mesmo endereço visto pelo Marauder. |
| Conexão e GATT | Conexão concluída; serviços Generic Attribute, Generic Access e serviços de exemplo descobertos. Característica Device Name lida (20 bytes). |
| Just Works sem bond, primeira tentativa | `Force_Rebond=0` aceito pelo controlador, mas sem evento de conclusão; timeout local `0xF0`. A documentação ST indica que o pedido pode não ser enviado quando há vínculo antigo no controlador. |
| Just Works sem bond, segunda tentativa | Com `Force_Rebond=1`, a tela mostrou `Encrypted`. A base de chaves `/int/.bt.keys` permaneceu com 532 bytes e SHA-256 igual ao do backup anterior. O Android ainda criou um vínculo local, que precisou ser removido antes do ensaio seguinte. |
| Relatório | O primeiro salvamento da leitura falhou: capacidade JSON insuficiente para nome e valor reais. Teste reproduzido e capacidade corrigida. Depois disso, o relatório de anúncio do telefone Android foi salvo, JSONL válido, FAP `0.5`, nome, endereço e `ad_data_hex` presentes. Um segundo relatório da leitura Device Name guardou 20 bytes, `security:encrypted` e `bond_requested:true`. |
| Just Works com bond | O telefone Android mostrou o diálogo de pareamento, que foi aceito. A Sonda mostrou `Encrypted`; o Android registrou `BOND_BONDED` e enlace LE criptografado. O hash da base `/int/.bt.keys` do Flipper mudou e permaneceu igual após reinício. Isto confirma armazenamento local da chave, não reutilização segura do vínculo. |
| Primeira reconexão após reinício | A Sonda reconectou e leu Device Name sem criptografia. O Android tentou iniciar `BOND_BONDING` de novo, aguardou 30 s e voltou a `BOND_NONE`. O telefone não estava mantido desbloqueado nesse ensaio. |
| Mostrar passkey | Uma tentativa terminou com `0x04`; a repetição terminou com timeout local `0xF0` porque a tela do telefone Android bloqueou. Com o telefone Android desbloqueado, o código mostrado pelo Flipper foi digitado no diálogo Android. A Sonda mostrou `Encrypted`; o Android registrou `BOND_BONDED` e criptografia LE. |
| Digitar passkey | O telefone Android mostrou um código de seis dígitos. Ele foi inserido no editor do Flipper e confirmado; ambos registraram pareamento e criptografia. |
| Reconexão do bond, inclusive após reinício | Após digitar passkey com bond, a Sonda reconectou ao mesmo anúncio. O Android registrou criptografia LE e o relatório de leitura Device Name guardou `security:encrypted`, `read_ok:true`, 20 bytes. O Flipper foi reiniciado; a base `/int/.bt.keys` permaneceu idêntica, e nova reconexão/leitura também registrou `security:encrypted`, `read_ok:true`, 20 bytes no relatório. |
| Comparação numérica | Na primeira tentativa os números mostrados divergiram e a comparação foi recusada, sem bond. Em nova tentativa após reconexão segura e reinício, os dois mostraram o mesmo número; a confirmação em ambos terminou com `Encrypted` no Flipper e `BOND_BONDED`/criptografia LE no Android. A causa da divergência inicial não foi isolada. |
| Retomada da varredura | Após desconexão, a varredura manual recebeu `0x82` do controlador e a lista ficou parada. A versão instalada do FAP foi atualizada para repetir a tentativa após um segundo quando esse status ocorre. |

## Verificação local

- `./tools/test.sh` passou, incluindo pacotes ACI de pareamento, eventos SMP, ordenação de seleção e relatório realista.
- `python3 -m unittest discover -s test`: 21 testes passaram.
- `./firmware/build.sh firmware` e `./firmware/build.sh ble-app` passaram para API 87.3.
- O patch Momentum aplicado no checkout aceitou `git apply --check --reverse`.

Os endereços BLE aleatórios podem mudar quando o anúncio do Android reinicia. Nenhum código de pareamento nem chave foi gravado neste documento ou nos relatórios.
