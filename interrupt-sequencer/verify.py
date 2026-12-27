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

if not __debug__:
    raise RuntimeError('Enable assertions')
u.reg_write(UC_ARM_REG_SP,0x2001fff0)
end = flash + 0xf000

def call(name, *args):
    for reg, val in zip((UC_ARM_REG_R0, UC_ARM_REG_R1), args):
        u.reg_write(reg,val)
    u.reg_write(UC_ARM_REG_LR,end|1)
    u.emu_start(sym[name]|1,end,count=5000)
    assert u.reg_read(UC_ARM_REG_PC)==end

def byte(name):
    return u.mem_read(sym[name],1)[0]

assert read(flash+4*(16+40)) == (sym['EXTI15_10_IRQHandler']|1)
for i in range(7):
    t=i*100
    write(0x40013c14,1<<13)
    call('EXTI15_10_IRQHandler')
    write(0x40020810,1<<13)
    call('user_button_task',t)
    call('user_button_task',t+29)
    assert byte('enabled_count')==i
    call('user_button_task',t+30)
    assert byte('enabled_count')==(i+1)%7
    write(0x40020810,0)
    call('user_button_task',t+40)
    call('user_button_task',t+70)
    assert byte('user_irq_active')==0
call('enable_next_led',700)
for level,t in [(1,710),(1,740),(0,800),(0,830)]:
    call('external_button_task',level,t)
assert byte('frequency_index')==1
for timestamp,expected in [(1329,1),(1330,0),(1830,1)]:
    call('update_led_states',timestamp)
    assert byte('led_state')==expected
for level,t in [(1,2000),(1,2030),(1,3999),(1,4000),(1,5000),(0,5010),(0,5040)]:
    call('external_button_task',level,t)
assert byte('selected_led')==1 and byte('frequency_index')==1
print('PASS: IRQ vector, 30 ms debounce, 6 LEDs and reset, 1 Hz toggling, single long hold')
