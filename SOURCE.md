# Origem e licença

A Sonda BLE deriva de [elhenro/flipper-ble-scanner](https://github.com/elhenro/flipper-ble-scanner), commit `1d2564a20b09ae26bd4d435304de55bf24fab3f1`, sob GPL-3.0. O arquivo-fonte foi obtido do tarball do commit, SHA-256 `08b8f95e784b46d59b853cda04b65f1122fdeb52e387a874925171e180c3b443`. O código derivado neste repositório permanece GPL-3.0.

Modificações: o app trabalha com um alvo selecionado e confirmado na tela. A primeira versão manteve só inventário BLE (passivo ou ativo) e leitura GATT seletiva, sem as ações de escrita, pareamento e notificação da referência. A versão 0.3 voltou a oferecer escrita e assinatura de notificações e indicações, agora com confirmação local de handle e bytes e com limites de tamanho e tempo, e acrescentou leitura em massa, perfil de reconexão automática, relatório JSONL de esquema 2 e o coletor Bluetooth Classic para Linux. A versão 0.5 acrescentou pareamento e bond iniciados somente por ação do operador, com confirmação do alvo na tela, e a recepção de anúncios BLE 5 por um Marauder Mini v3, pela UART GPIO ou por importação USB.

O patch de firmware vem da mesma origem e revisão. A este repositório pertencem dois acréscimos: o reconhecimento da pilha `ble_full_ext_adv`, usado apenas pelo build experimental, e a configuração temporária de IO e autenticação para pareamento como central (API 87.3).

A ponte BLE5 em `firmware/sonda_marauder_bridge/` foi escrita para este repositório e usa a biblioteca [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) 2.3.8, baixada pelo script de build e não redistribuída aqui. `firmware/patches/marauder-sonda-ble5.patch` aplica-se ao [ESP32 Marauder](https://github.com/justcallmekoko/ESP32Marauder) v1.12.1 e é experimental.
