.syntax unified
.cpu cortex-m4
.thumb
.section .text
.align

/* int checkAnswer(int answer, int correct): returns 1 or 0. */
.global checkAnswer
.type checkAnswer, %function
.thumb_func
checkAnswer:
    CMP r0, r1
    BEQ answerRight
    MOV r0, #0
    BX lr
answerRight:
    MOV r0, #1
    BX lr
.size checkAnswer, .-checkAnswer

/* int countSpecials(int *berries): sum the three special flags. */
.global countSpecials
.type countSpecials, %function
.thumb_func
countSpecials:
    LDR r1, [r0]
    LDR r2, [r0, #4]
    LDR r3, [r0, #8]
    ADD r0, r1, r2
    ADD r0, r0, r3
    BX lr
.size countSpecials, .-countSpecials

/* int pieEnding(int *used): call countSpecials then classify.
   Return 0 = Basic, 1 = Bakewell, 2 = Bow-tastic. */
.global pieEnding
.type pieEnding, %function
.thumb_func
pieEnding:
    PUSH {r4, lr}
    BL countSpecials
    CMP r0, #0
    BEQ endingBasic
    CMP r0, #3
    BEQ endingBest
    MOV r0, #1
    B endingDone
endingBasic:
    MOV r0, #0
    B endingDone
endingBest:
    MOV r0, #2
endingDone:
    POP {r4, pc}
.size pieEnding, .-pieEnding
