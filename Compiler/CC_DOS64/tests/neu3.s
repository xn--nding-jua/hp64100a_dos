// Funktionen in Assembler: Parameter sind %0, %1, ...
.func twice 1
LDA %0; ADA %0; RET 1
.func third 3
        LDA %2
        RZA ok
        CLA
ok:     RET 1
