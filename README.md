/****************REPOSITÓRIO PRIVADO*****************/
Descrição breve da execução do trabalho, quanto ao código e a montagem.

Códigos criados com base no repositório do professor Hans Jorg Andreas Schneebeli.
Uma observação é que a pasta contém uma diversidade de arquivos, aos quais alguns não tem necessidade de ser instalados para compilar.
Arquivo CMakeList foi uma tentativa, mantive ele no repositório para destacar que tentei por ele, mas que consegui usar o Makefile sem problemas.
Outro, é o arquivo gravar.ps1, que nada mais é uma sequência de comandos do powershell o J-Link e gravar o código da placa, como proposto na apostila.

Eu parti da pasta do laboratório 33, que usava o slider control, que no meu ver é o que havia mais periféricos e funções requisitadas no trabalho.
Os arquivos "saida.c" e "saida2.c" são arquivos que criei usando o arquivo do conversor .wav para .c disponibilizado pelo professor. Os dois sons ficaram com uma taxa de 8KHz, cada um com aproximadamente 1 segundo de duração. Na pasta também estão os arquivos .wav para verificação do sinal. O arquivo .c gerado, se trata de um vetor com valores entre 32767 (2^15-1) até -32767 (-2^15+1).

Lógica da máquina de ritmos está no código main.c, o "struct Rhythm_t" junta o nome e o padrão num pacote só, e a tabela rhythms guarda três deles, que vêm do artigo do Rhythm Circle. Como a tabela é static const, ela não muda durante o programa, e o TRACK_N diz que são 3, um para cada RITMO do menu.

Tentei comentar os códigos o máximo possível, caso tenha alguma observação gostaria que me encaminhasse para que eu possa rever.





#References
[Conversão .wav para .c](https://github.com/hans-jorg/Wave2C)

[EMF32GG Reference Manual](https://www.silabs.com/documents/public/reference-manuals/EFM32GG-RM.pdf)

[EFM32GG990 Data Sheet](https://www.silabs.com/documents/public/data-sheets/efm32gg-datasheet.pdf)

[AN0020](https://www.silabs.com/documents/public/application-notes/AN0020.pdf)

