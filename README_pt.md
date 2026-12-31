# SIRFA: firmware do leitor

[English version](README.md)

O **SIRFA** (*Sistema de Interrogação por Radiofrequência para Autenticação*) é um leitor portátil que autentica produtos pela sua resposta espectral. Emite um tom de cada vez entre **4 e 8 GHz** por uma antena e mede a potência recebida numa segunda antena.

Este repositório contém o programa do microcontrolador STM32H7A3 da placa-mãe e um leitor simulado que corre num PC.

**[Experimentar o simulador do leitor](https://jorges15.github.io/sirfa-firmware/)** no browser, com o ecrã e a lógica reais do firmware.

## Sobre o projeto

O SIRFA é um projeto académico, desenvolvido na unidade curricular de Projeto da Licenciatura em Engenharia Eletrotécnica e de Computadores da Escola de Tecnologia e Gestão (ESTG) da Universidade de Leiria e Oeste (ULO), no ano letivo de 2026/2027.

Está dividido em quatro repositórios:

| Repositório | Conteúdo | Online |
|---|---|---|
| [sirfa-hardware](https://github.com/JorgeS15/sirfa-hardware) | Esquemas e placas de circuito impresso, em KiCad | [Vista 3D das placas](https://jorges15.github.io/sirfa-hardware/) |
| **sirfa-firmware** | Programa do microcontrolador e leitor simulado | [Simulador do leitor](https://jorges15.github.io/sirfa-firmware/) |
| [sirfa-software](https://github.com/JorgeS15/sirfa-software) | Programa para Windows que controla o leitor e exporta as medições |  |
| [sirfa-rf-budget](https://github.com/JorgeS15/sirfa-rf-budget) | Ferramenta de análise usada para dimensionar as cadeias TX e RX | [Balanço RF](https://jorges15.github.io/sirfa-rf-budget/) |

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `core/` | Lógica de medição, sem qualquer acesso ao hardware |
| `board/` | Programa do STM32H7A3: drivers, interrupções e linker script |
| `ui/` | Ecrã tátil, em inglês e português |
| `sim/` | Leitor simulado, com relógio virtual e verificação da sequência de alimentação |
| `tests/` | Testes no PC |
| `tools/` | `sirfa-sim` e o script que gera os tipos de letra |
| `cmake/` | Toolchain e transferência das bibliotecas |
| `docs/` | [Programa da placa](docs/board.md), [domínios de alimentação](docs/power.md), [ecrã tátil](docs/screen.md), [protocolo série](docs/protocol.md) e [memória cifrada](docs/storage.md) dos perfis das tags, em inglês |

`core/include/sirfa/hal.h` tem tudo o que o `core` precisa do hardware. A placa e o leitor simulado fornecem cada um a sua versão.

`core/include/sirfa/reader.h` é o que os ecrãs e os comandos USB usam: ligar e desligar a cadeia RF, registar tag, verificar tag (um perfil ou todos), tom manual, varrimento manual e STOP. `console.h` acrescenta-lhe o protocolo série. Nenhuma das funções bloqueia.

## Compilar e testar num PC

São precisos o CMake 3.22 ou mais recente, o Ninja e o GCC ou Clang (no Windows, MinGW-w64).

```
cmake --preset pc
cmake --build --preset pc
ctest --preset pc
```

No VS Code, abrir a pasta, aceitar as extensões recomendadas e escolher o preset "PC: simulated reader and tests".

## Experimentar o leitor simulado

```
build/pc/sirfa-sim sweep 4000 8000 10    # varrimento em MHz, em CSV
build/pc/sirfa-sim verify 1 1            # regista a tag 1 e verifica a tag 1
build/pc/sirfa-sim verify 1 2            # regista a tag 1 e verifica a tag 2
build/pc/sirfa-sim serve                 # protocolo série em stdin e stdout
```

As tags e o percurso entre as antenas são inventados para exercitar o código. Os valores de NCC da simulação não preveem os do leitor real.

## Compilar o simulador do ecrã

A [versão online](https://jorges15.github.io/sirfa-firmware/) segue o branch `main`. Para a compilar:

```
mkdir -p build/web
sim/web/build.sh build/web/index.html
```

São precisos o clang e o wasm-ld, em Linux, e acesso à Internet para transferir o LVGL. O resultado é um ficheiro HTML que abre em qualquer browser. A lógica (`core/`) e o desenho (`ui/`) são os da placa. A página partilha o aspeto (`sim/web/site.css`) com a vista 3D das placas, no sirfa-hardware.

## Compilar para a placa

É também precisa a toolchain GNU Arm Embedded (`arm-none-eabi-gcc`) e, da primeira vez, acesso à Internet para transferir as bibliotecas.

```
cmake --preset board
cmake --build --preset board
```

Se o `arm-none-eabi-gcc` não estiver no PATH, definir a variável de ambiente `ARM_TOOLCHAIN_BIN` com a pasta onde está. No VS Code, escolher o preset "Board: firmware for the STM32H7A3".

O resultado são os ficheiros `sirfa-firmware.elf`, `.bin` e `.hex` em `build/board/board`. Cada pull request também os tem, nos artefactos das verificações. Programar o `.hex` com o STM32CubeProgrammer e um ST-LINK, **sem apagamento total do chip**, que eliminaria a chave dos perfis guardados.

## Estado atual

- O programa da placa compila, mas ainda não correu em hardware.
- Os detetores usam o declive e a interseção típicos do datasheet do AD8318. Ainda não há calibração.
- O limiar de verificação (0,95) e a margem para o segundo perfil (0,02) são provisórios até haver medições de tags reais.
- Um varrimento tem até 2001 pontos: 4 a 8 GHz em passos de 2 MHz.
- As frequências seguem uma grelha de 10 kHz no VCO, o que as torna exatas. A grelha é de 20 kHz no RF16 e de 40 kHz no RF32.

## Autor

Jorge Santos, ESTG, Universidade de Leiria e Oeste.

Orientador: Professor Doutor Luís Miguel Moreira Mendes.
