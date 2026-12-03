# Protocolo de bancada BLE

1. Registrar firmware, API, hash dos FAPs, bateria e versão da pilha de rádio. Confirmar backup e caminho de reversão antes de atualizar o Flipper.
2. Identificar fisicamente até três aparelhos próprios, afastar os demais quando possível e anotar quais anunciam BLE. Não conectar a dispositivo apenas porque apareceu na lista.
3. Medir cinco minutos com a referência, cinco minutos com a Sonda BLE passiva e cinco minutos com a Sonda BLE ativa, no mesmo local e com os mesmos alvos. Reiniciar o app entre modos. Comparar eventos recebidos e processados, descartes internos, eventos malformados, endereços vistos e respostas de scan; anotar quais aparelhos próprios estavam de fato anunciando. O contador local não mede perda no ar nem total de aparelhos com Bluetooth ligado.
4. Na Sonda BLE, confirmar **um** alvo próprio, descobrir serviços e ler uma característica escolhida. Registrar erro ATT, leitura concluída, truncamento e política esperada.
5. No alvo de teste com permissão de escrita, confirmar handle e bytes na tela. Verificar Write Request, Write Command e descritor separadamente; confirmar no periférico o efeito e distinguir resposta ATT de simples aceite HCI. Cancelar uma edição antes do envio e confirmar ausência de alteração.
6. No alvo de teste com CCCD, habilitar notificação e indicação separadamente. Medir eventos recebidos, perda por fila, confirmação da indicação e parada por cancelamento/30 s. Verificar o CCCD após desligar e após desconectar; a restauração do valor anterior ainda não está garantida.
7. Confirmar leitura em massa em alvo próprio; testar leitura de 20, 21 e 512 bytes, erro ATT em item intermediário, limite de 128 observações, cancelamento e falha de SD. Conferir um JSONL por observação e o mesmo `session_id`.
8. Ativar perfil automático para MAC público ou aleatório estático de alvo próprio. Verificar alvo ausente, mesmo nome em outro MAC, tipo de endereço diferente, falhas repetidas, cancelamento na lista e reinício do app. Nunca habilitar para endereço privado rotativo.
9. Salvar JSONL e confirmar MAC, nome, fabricante e valor hexadecimal no cartão SD. Analisar com `tools/analyze.py` e política local em `local/`; um candidato exige repetição e revisão humana.
10. Se houver adaptador BR/EDR no Linux, executar `tools/classic_bridge.py` apenas com MACs próprios permitidos e conferir nome, classe e UUIDs. Sem adaptador, marcar pendente.
11. Conferir que NFC, Sub-GHz e Bluetooth com o app do telefone continuam operando. Se algo falhar, restaurar o pacote anterior e registrar o resultado.

Anúncios estendidos, pareamento/passkey/bonding e a ponte Classic para a tela do Flipper seguem pendentes dos gates de firmware e hardware descritos no plano de expansão.

Sem o Flipper conectado e sem alvos próprios identificados, registrar a etapa como pendente, não como aprovada.
