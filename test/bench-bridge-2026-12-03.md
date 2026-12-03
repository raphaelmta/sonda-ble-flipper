# Bancada da ponte BLE5 — 03/12/2026

## Flipper

- FAP `0.4` compilado no Momentum fixado e copiado para `/ext/apps/Bluetooth/ble_scanner.fap`.
- Primeira tentativa com 512 bytes por anúncio esgotou a RAM ao abrir. O limite foi reduzido para 255 bytes por anúncio; comprimento original e estado de truncamento são registrados.
- Após a correção, o aplicativo abriu com 47.792 bytes de heap livre. A tela oferece `Passive`, `Active` e `Marauder BLE5`.
- Com o firmware Marauder v1.12.1 original, o modo auxiliar terminou em cinco segundos com erro `0xFD`, sem travar. O app foi encerrado após o teste.

## Marauder Mini v3

- `esptool flash-id` identificou ESP32-C5, flash física de 16 MB e interface CH340 em `/dev/ttyUSB0`.
- Backup completo em `firmware/vendor/backups/marauder-mini-v3-original-16m.bin` (fora do Git), SHA-256 `21f0685190dad49c4ac3e15fb84d1a54ef94219b97e1ab2e1c2c79a062ab5b41`.
- Tabela real: `app0` em `0x10000`, tamanho 1920 KiB; `app1` em `0x1f0000`, tamanho 1920 KiB. `app0` contém imagem válida; `app1` não contém cabeçalho válido. Nenhuma partição foi modificada nesta etapa.
- O slot `app0` original foi extraído em `firmware/vendor/backups/marauder-mini-v3-original-app0.bin`, SHA-256 `0abe00c7d28396de0fb174c68392f4299588f72a67c02b2cf0b534105fc0d116`; o hash interno da imagem ESP32-C5 é válido.
- A ponte dedicada compilou em `dist/marauder-bridge/sonda_marauder_bridge.ino.bin` (763.472 bytes), SHA-256 `f35b82fdc314ae022c862d87f8822dbf60581e86566cfd7977b1080b06c0d642`. Ela cabe em `app0`, declara chip C5 e flash lógica de 8 MB. O módulo tem flash física maior, mas o firmware original também declara 8 MB.
- A build pública do Marauder completo v1.12.1 falhou na biblioteca TFT_eSPI, que não inclui suporte ao C5 nessa configuração. O patch `marauder-sonda-ble5.patch` permanece experimental. A ponte dedicada compilada usa apenas NimBLE e mantém o protocolo SB1.

## Validação de software

`./tools/test.sh`, `python3 -m unittest discover -s test` e `./firmware/build.sh ble-app` passaram. O dono autorizou a gravação temporária do slot `app0` para testar a ponte com o anúncio estendido do telefone Android.

## Reversão preparada

Com o app Sonda fechado e a porta direta CH340 livre, restaurar somente o slot de aplicativo original preserva a tabela de partições e NVS:

```sh
ESPL="$HOME/.arduino15/packages/esp32/tools/esptool_py/5.1.0/esptool"
"$ESPL" --chip esp32c5 -p /dev/ttyUSB0 write-flash 0x10000 firmware/vendor/backups/marauder-mini-v3-original-app0.bin
```

O backup de 16 MB também permite recuperação total se necessário.

## Após autorização de gravação

A primeira imagem de 763.472 bytes foi gravada somente em `app0` (`0x10000`); o `esptool` confirmou o hash da flash. Pela CH340 direta, a ponte respondeu `SB1,READY` e transmitiu 13 quadros de anúncios em 15 segundos, todos com CRC válido. Todos eram legados nessa janela. Pela UART GPIO do Flipper, a Sonda terminou em `0xFD`, então a conexão física/canal UART ainda precisa de diagnóstico. Essa primeira captura não identificou o telefone Android.

## Varredura estendida confirmada no C5

A primeira imagem Arduino foi compilada com a opção NimBLE de anúncios estendidos desativada; ela recebia somente eventos legados. O script de build passou a definir `CONFIG_BT_NIMBLE_EXT_ADV=1` para C e C++. A imagem atual tem 752.688 bytes, SHA-256 `53aeb1691a6de867ca0b798015e75c70bbc2d30acf4c52ba039a5f082a65277b`; `esptool` confirmou o hash após gravar em `app0`. Símbolos de `NimBLEScan::setPhy`, `getSetId` e `getDataStatus` estão presentes no ELF.

Em uma captura direta de 15 segundos, a ponte respondeu `SB1,READY`, emitiu 14 quadros válidos (zero CRC ruim), dos quais dois tinham o flag legacy desligado. Um deles continha o nome local completo do telefone próprio (20 bytes), endereço BLE aleatório, SID `0x02`, PHY primário `1`, PHY secundário `1`, RSSI obtido no quadro e payload de 25 bytes (flags e nome completo). Esse endereço BLE rotativo difere do endereço Bluetooth estável do telefone. Nome, endereço e payload ficam fora do Git. A captura é evidência do anúncio do nRF Connect, sem identificação automática por nome apenas.

## Integração por USB

O FAP passou a oferecer `Marauder USB`: o computador recebe quadros SB1 pela CH340, filtra pelo nome completo ou MAC explicitamente informado, verifica CRC e transfere a captura para o cartão SD do Flipper. A Sonda importa o arquivo, apresenta a seleção local e só salva o JSONL após confirmação no aparelho. Essa rota foi implementada porque a UART GPIO ainda não respondeu em nenhuma das duas opções de canal do Momentum.

Com as duas portas USB conectadas e o anúncio do nRF Connect ativo, `tools/marauder_usb_import.py --name '<nome do anúncio>' --seconds 20` transferiu um único quadro válido e estendido. Na tela do Flipper, a lista mostrou o nome, e os detalhes mostraram `Extended SID 2 PHY 1/1`. Após segurar OK e confirmar, a tela mostrou `Report saved`. O JSONL recebido da SD foi analisado localmente: sessão `scan_mode=marauder_usb`, `received=1`, `processed=1`, `malformed=0`; observação `collector=marauder-c5`, nome igual ao do anúncio, endereço aleatório, `advertising=extended`, `sid=2`, PHYs `1/1`, `original_ad_len=25`, `data_status=0`, sem fabricante e com `ad_data_hex` de 25 bytes igual ao payload capturado. O endereço aleatório mudou desde a captura anterior, como esperado para o anunciante móvel. O conteúdo completo do relatório permanece fora do Git.
