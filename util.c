
void delay_10ms(void)
{
	__asm {
        ldx #$0a
outer:  ldy #$c8
inner:  dey
        bne inner
        dex
        bne outer
    };
}
