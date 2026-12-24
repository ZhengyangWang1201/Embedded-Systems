import tkinter as tk, serial, time, csv
from serial.tools.list_ports import comports
from collections import deque
from pathlib import Path
root=tk.Tk()
root.title("PWM   /   NUCLEO-F429ZI     •     TIM2 Input Capture")
c=tk.Canvas(root,width=840,height=425,bg='#102033',highlightthickness=0)
c.pack()
port=None
buf=b''
data=deque(maxlen=200)
paused=False
recorded=False
last=0
def label(x,y,t,size=12,color='#dceafb'):
    c.create_text(x,y,text=t,anchor='w',fill=color,font=('Segoe UI',size))
def draw():
    c.delete('all')
    t,p,h,l,a,m,on=data[-1]
    label(24,25,f'{port.port if port else "Offline"}    /    {"Auto fade" if m else "Manual"}    /    {"ON" if on else "OFF"}       ADC  {a}       {t/1000:.2f} s')
    label(24,66,f'Frequency {16000000/p:.2f} Hz     Duty {100*h/p:.2f} %       High time {h/16:.2f} µs' if p else f'No full cycle   ·   Level {l}   ·   Check D33–D32 or hold B1',16,'#5fe2c3')
    label(24,108,'Digital waveform reconstructed from the latest cycle   ·   200 µs/div')
    for i in range(21):
        x=60+i*37
        c.create_line(x,135,x,235,fill='#29435e')
    for y,v in [(145,'1'),(225,'0'),(305,'100%'),(395,'0%')]:
        label(8,y,v,10)
        c.create_line(60,y,800,y,fill='#39536e')
    if p:
        x=60
        while x<800:
            b=min(800,x+h/16*.185)
            e=min(800,x+p/16*.185)
            c.create_line(x,225,x,145,b,145,b,225,e,225,fill='#5fe2c3',width=2)
            x=e
    else:
        c.create_line(60,225-80*l,800,225-80*l,fill='#5fe2c3',width=2)
    label(24,272,'Duty cycle   ·   Last 8 s   ·   Gaps indicate missing cycles')
    prev=None
    for ts,per,hi,*_ in data:
        pt=(800-(t-ts)*.0925,395-90*hi/per) if per else None
        if pt and prev and 0<pt[0]-prev[0]<10:
            c.create_line(*prev,*pt,fill='#ffcc74',width=2)
        prev=pt
def poll():
    global port,buf,last,recorded
    try:
        if not port:
            dev=next((z.device for z in comports() if z.vid==0x483 and z.pid==0x374b),None)
            if dev:
                port=serial.Serial(dev,115200,timeout=0)
                buf=b''
        if port:
            buf+=port.read(port.in_waiting)
            while b'\n' in buf:
                line,buf=buf.split(b'\n',1)
                if paused or not line.startswith(b'P,'): continue
                try: row=list(map(int,line.split(b',')[1:]))
                except ValueError: continue
                if len(row)!=7: continue
                if data and row[0]<=data[-1][0]: data.clear()
                data.append(row)
                last=time.monotonic()
                draw()
                if not recorded and len(data)==200 and sum(r[1]>0 for r in data)>150:
                    recorded=True
                    save()
    except (OSError,serial.SerialException):
        if port: port.close()
        port=None
    if not paused and time.monotonic()-last>1:
        c.delete('all')
        label(30,55,'Waiting for ST-LINK data. Check USB and close other serial apps.')
    root.after(40 if port else 800,poll)
def toggle():
    global paused
    paused=not paused
    button.config(text='Resume' if paused else 'Pause')
def save():
    if not data:return
    path=Path(__file__).with_name(time.strftime('PWM_%Y%m%d_%H%M%S.csv'))
    with path.open('w',newline='') as f:
        w=csv.writer(f)
        w.writerow('ms,period_ticks,high_ticks,level,ADC,auto,on,Hz,duty_percent'.split(','))
        for r in data:
            w.writerow(r+([16e6/r[1],100*r[2]/r[1]] if r[1] else ['','']))
    status.config(text='Saved '+path.name)
button=tk.Button(root,text='Pause',command=toggle,width=12)
button.pack(side='left',padx=12,pady=10)
tk.Button(root,text='Save CSV',command=save,width=14).pack(side='left')
status=tk.Label(root,text='D33 → D32    |    Hold B1 to switch modes')
status.pack(side='right',padx=15)
poll()
root.mainloop()

