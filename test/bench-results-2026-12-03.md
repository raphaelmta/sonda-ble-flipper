# Bancada BLE — 2026-12-03

Equipamento: Flipper Zero com Momentum `d3f89dfe`, API 87.2 e pilha `ble_full`; telefone Android próprio com nRF Connect for Mobile, anunciante conectável com nome local e **Sample configuration** do servidor GATT. A seleção do alvo foi feita na lista do Flipper. Endereços e valores completos permanecem em `local/`, excluída do Git.

| Caso | Resultado observado |
|---|---|
| Varredura ativa | Nome local de 20 bytes, endereço BLE aleatório, dados brutos do anúncio e RSSI salvos em JSONL. O endereço BLE do anunciante mudou entre sessões e não corresponde ao endereço Bluetooth Classic do telefone. |
| Conexão e descoberta | Após remover temporariamente o bond do Bluetooth normal do Flipper no Galaxy, conexão estável e descoberta dos serviços, incluindo Heart Rate e serviço personalizado do nRF Connect. |
| Leitura individual | Device Name lido com 20 bytes e valor completo salvo, `read_ok:true`. |
| Leitura em massa | 34 observações; 8 leituras bem sucedidas e 26 falhas de procedimento da pilha ST (`error_source:"stack"`, `error_code:145`, `att_error:0`). A conexão persistiu até o fim. A causa das falhas por característica ainda não foi determinada. |
| Notificação | Escrita `01 00` no CCCD da Heart Rate Measurement aceita; evento recebido e salvo com `source:"notification"`, `value_hex:"0467"`, `stream_dropped:0`. |
| Escrita confirmada | Escrita `01` no Heart Rate Control Point do servidor de exemplo; JSONL com `write_attempted:true`, `write_done:true`, `write_confirmed:true`, sem erro. Esse comando reinicia o acumulador de energia do *servidor de exemplo* quando suportado; nenhum efeito em outro serviço foi inferido. |
| Indicação | Escrita `02 00` no CCCD da característica personalizada `0000aaa2-0000-1000-8000-aabbccddeeff` aceita; nenhum evento de indicação recebido durante a observação. Recepção ponta a ponta ainda pendente. |

O vínculo Bluetooth normal anterior causava encerramento da sessão GATT: no log do Android, a tentativa de criptografia falhou com razão HCI `0x3D` (MIC failure). A Sonda não implementa a chave daquele bond. Após a bancada, o vínculo BLE foi restaurado no Galaxy com o código exibido pelo Flipper. O app oficial inicialmente manteve uma associação antiga e não conectou; após usar **Forget Flipper** somente no app e selecionar novamente o Flipper, ele mostrou bateria, versão, cartão SD e estado **Synced**. Nenhum vínculo de outros dispositivos no Flipper foi removido.

Validações de software: `./tools/test.sh` aprovado; `python3 -m unittest discover -s test` aprovado; `./firmware/build.sh ble-app` compilou o FAP. O firmware `full_extended` ainda não cabe no layout desta revisão: excede o início da região por 31.892 bytes. Não havia adaptador BR/EDR no Linux para validar o coletor Classic.

Artefatos locais, excluídos do Git: `local/bench-report-galaxy-active.jsonl`, `local/bench-report-galaxy-gatt.jsonl`, `local/bench-galaxy-bulk-error-domain/`, `local/bench-galaxy-heart-notify.jsonl`, `local/bench-galaxy-heart-write.jsonl` e `local/bench-galaxy-indicate-subscribe.jsonl`.
