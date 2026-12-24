# Run from project root after make. pip install unicorn
from unicorn import *
from unicorn.arm_const import *
from pathlib import Path
import subprocess
base = 'build_F429ZI/STM32F429ZI'
sym = {n:int(a,16) for a,k,n in (l.split() for l in subprocess.check_output(
    ['arm-none-eabi-nm',base+'.elf'],text=True).splitlines() if len(l.split())==3)}
u=Uc(UC_ARCH_ARM, UC_MODE_THUMB|UC_MODE_MCLASS)
flash=0x8000000
for a,size in [(flash,0x10000),(0x20000000,0x20000),(0x40000000,0x30000),(0xe000e000,4096)]:
    u.mem_map(a,size)
u.mem_write(flash,Path(base+'.bin').read_bytes())
u.mem_write(sym['_sdata'],bytes(u.mem_read(sym['_sidata'],sym['_edata']-sym['_sdata'])))
def read(a): return int.from_bytes(u.mem_read(a,4),'little')
def write(a,v): u.mem_write(a,v.to_bytes(4,'little'))
irq=sym['TIM6_DAC_IRQHandler']|1
assert read(flash+4*(16+54))==irq
u.reg_write(UC_ARM_REG_SP,0x2001fff0)
end=flash+0xf000
def tick(adc,button=0,n=1):
    write(0x40020810,button<<13)
    write(0x40012000,2)
    write(0x4001204c,adc)
    for _ in range(n):
        u.reg_write(UC_ARM_REG_LR,end|1)
        u.emu_start(irq,end,count=500)
        assert u.reg_read(UC_ARM_REG_PC)==end
    return read(0x4000043c)
assert tick(0)==0
assert tick(2048,n=250)==8002
assert tick(4095,n=250)==16000
tick(4095,1,15)
assert tick(4095,0,30)==16000
for expected in [0,16000]:
    tick(4095,1,100)
    assert tick(4095,0,50)==expected
assert tick(4095,1,1024)==0
assert tick(4095,0,2000)==16000
assert tick(4095,0,2000)==0
tick(4095,1,2100)
assert tick(4095,0,40)==16000 and read(sym['state']+4)==0
print('PASS: IRQ vector, filtered ADC 0/2048/4095, bounce, off/on, 4s ramp, long hold')
