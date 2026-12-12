# Etapa 02: teste dos fios do cooler com o voltímetro do Uno

Montagem temporária para conferir, **sem multímetro**, se os fios azul (PWM) e amarelo (tacômetro) do cooler Delta QUR0812SH podem ser ligados a pinos do Uno, ou seja, se ficam em até 5,5 V. O Uno roda um programa separado (`firmware-atmega/diag/voltimetro.c`), que mede o `A3` através de um divisor 100 kΩ/100 kΩ.

![Montagem do teste](montagem.svg)

## Ligações

| Onde | Ligação |
|---|---|
| CH2 `+` (12,0 V, ~0,8 A) | trilho `+` de cima |
| CH2 `−` | trilho `−` de cima, com jumper para o trilho `−` de baixo |
| Uno `GND` | trilho `−` de baixo. **Sem o GND comum a leitura não vale** |
| Uno | USB do computador. O fio do `D0` fica solto durante a gravação |
| Coluna 16, linha `f` | **ponta de prova**: primeiro o fio azul do cooler, depois o amarelo |
| 100 kΩ | da coluna 16 à 19 (linha `g`) |
| 100 kΩ | da coluna 19 à 22 (linha `h`) |
| Coluna 19, linha `j` | → Uno **`A3`** |
| Coluna 22, linha `j` | → trilho `−` de baixo |
| Cooler vermelho (pino 2) | trilho `+` de cima (12 V) |
| Cooler preto (pino 3) | trilho `−` de baixo |

O divisor fica na metade de **baixo**, em colunas que continuam livres na montagem completa da etapa 02. Os LM35 e o divisor da UART (metade de cima) podem ficar montados; o ESP32 e o resto não participam do teste.

## Passo a passo

1. Desconecte o fio do `D0` e grave o voltímetro:
   `make -C firmware-atmega flash-diag PORT=/dev/ttyACM1`
2. Monte o divisor e o GND do Uno. Ajuste o CH2 para 12,0 V / 0,8 A pelo visor, ligue o vermelho e o preto do cooler e ligue a saída. O cooler gira no máximo.
3. Abra a leitura: `arduino-cli monitor -p /dev/ttyACM1 -c baudrate=38400`. Com a coluna 16 solta, deve aparecer `fio = 0,00 V ... OK`.
4. Encoste o **azul** na coluna 16. O esperado é `OK`, entre 3,3 e 5 V.
5. Troque pelo **amarelo**. O esperado é `OK`, entre 0 e poucos volts: sem pull-up, o tacômetro não tem tensão própria.
6. **Opcional (confere os trilhos):** um jumper da coluna 16 até o trilho `+` de cima deve dar `PERIGO` (12 V).
7. Se tudo der `OK`: desmonte o divisor, regrave o firmware principal (`make -C firmware-atmega SIM=0 flash PORT=/dev/ttyACM1`) e siga a montagem da etapa 02. Se der `DUVIDOSO` ou `PERIGO`, não ligue o fio ao Uno.

## Wokwi

O `diagram.json` desta pasta usa um potenciômetro de 0 a 5 V no lugar do fio do cooler, para ver o voltímetro funcionando. Compile com `make -C firmware-atmega diag-volt` e carregue `firmware-atmega/build/voltimetro.hex`. A saída aparece no monitor serial do Wokwi.
