# Meia Noite EQ (VST3)

EQ simples da Meia Noite Produções: 4 bandas (shelf de graves, 2 sinos com Q, shelf de agudos), filtros passa-altas e passa-baixas (12 a 48 dB/oct) e ganho de saída. A curva na tela é exatamente a resposta do áudio.

Parte da coleção de plugins Meia Noite, com o kit visual MNKit (pasta `MNKit`).

## Baixar

https://github.com/Mmvlp94/meia-noite-eq/releases/latest/download/MeiaNoiteEQ-VST3-Windows.zip

## Instalar (Windows)

1. Extraia o zip. Dentro dele está a pasta `Meia Noite EQ.vst3`.
2. Copie essa pasta inteira para `C:\Program Files\Common Files\VST3`.
3. Na DAW, reescaneie os plugins. Ele aparece como efeito de EQ, em "Meia Noite Producoes".

## Dicas

- No gráfico: arraste os pontos (HP, L, 1, 2, H, LP) para mudar frequência e ganho; duplo clique zera o ganho (no HP/LP liga e desliga); a roda do mouse em cima dos pontos 1 e 2 muda o Q. Arrastar o HP ou o LP desligado liga o filtro.
- Duplo clique num knob de ganho volta para 0 dB.
- Os filtros passa-altas e passa-baixas têm botão ON; desligados, não alteram o som.

## Observações

- Este projeto usa o JUCE com licença AGPLv3, por isso o repositório precisa ser público. Para vender o plugin ou fechar o código, é preciso uma licença paga do JUCE.
- O plugin já inclui o runtime do Visual C++, então não precisa instalar nada extra no PC.
