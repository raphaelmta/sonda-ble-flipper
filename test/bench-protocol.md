# Protocolo de bancada BLE

1. Registrar firmware, API, hash dos FAPs, bateria e versão da pilha de rádio. Confirmar backup e caminho de reversão antes de atualizar o Flipper.
2. Identificar fisicamente até três aparelhos próprios, afastar os demais quando possível e anotar quais anunciam BLE. Não conectar a dispositivo apenas porque apareceu na lista.
3. Medir cinco minutos com a referência, cinco minutos com a Sonda BLE passiva e cinco minutos com a Sonda BLE ativa, no mesmo local e com os mesmos alvos. Reiniciar o app entre modos. Comparar eventos recebidos e processados, descartes internos, eventos malformados, endereços vistos e respostas de scan; anotar quais aparelhos próprios estavam de fato anunciando. O contador local não mede perda no ar nem total de aparelhos com Bluetooth ligado.
4. Na Sonda BLE, confirmar **um** alvo próprio, descobrir serviços e ler **uma** característica escolhida. Registrar se houve erro ATT, leitura concluída, truncamento e política esperada. Parear, escrever, inscrever notificações e ler em massa estão fora do teste.
5. Salvar o JSONL e confirmar no cartão SD. Analisar com `tools/analyze.py` e política local em `local/` (fora do Git); um candidato requer repetição e revisão humana, nunca será rotulado confirmado automaticamente.
6. Conferir que as outras funções do Flipper usadas no dia a dia (NFC, Sub-GHz, Bluetooth com o app do telefone) continuam operando com o firmware novo. Se algo falhar, restaurar o pacote anterior e registrar o resultado.

Sem o Flipper conectado e sem alvos próprios identificados, registrar a etapa como pendente, não como aprovada.
