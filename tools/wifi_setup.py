"""Configure a nearby ESP32 via USB. Never persist or echo credentials."""
import queue
import time
from threading import Thread
import tkinter as tk
from tkinter import ttk,messagebox
from pathlib import Path
import serial
from serial.tools.list_ports import comports

events=queue.Queue()
def packet(name,password):
    name=name.encode('utf-8')
    password=password.encode('utf-8')
    if not 1<=len(name)<=32 or b'\0' in name:
        raise ValueError('网络名称需为 1 至 32 个 UTF-8 字节。')
    if password and not 8<=len(password)<=63:
        raise ValueError('密码需为 8 至 63 个 UTF-8 字节，开放网络可留空。')
    return b'W'+name.hex().encode()+b','+password.hex().encode()+b'\n'

def send(data):
    try:
        identity=Path(__file__).resolve().parents[1]/'local'/'usb-serial.txt'
        expected=identity.read_text().strip() if identity.is_file() else None
        ports=[p.device for p in comports() if (p.vid,p.pid)==(0x1a86,0x55d3)
               and (not expected or p.serial_number==expected)]
        if len(ports)!=1:
            events.put(('未找到唯一的像素小店，请检查 USB 数据线。',True))
            return
        dev=serial.Serial(baudrate=115200,timeout=.4,write_timeout=2)
        dev.dtr=dev.rts=False
        dev.port=ports[0]
        dev.open()
        sent=False
        with dev:
            end=time.monotonic()+53
            while time.monotonic()<end:
                line=dev.readline().decode('ascii','ignore').strip()
                if not sent:
                    if line.startswith('ORBIT ') or line.startswith('DANCE '):
                        dev.write(b'\n'+data)
                        sent=True
                    continue
                if line=='WIFI testing':
                    events.put(('正在连接 2.4 GHz 网络，请保持音乐暂停…',False))
                if line=='WIFI saved':
                    events.put(('网络已保存，正在从互联网获取北京时间…',False))
                if line.startswith('TIME source=NTP'):
                    events.put(('配网成功，已通过网络同步北京时间。',True))
                    return
                if line=='WIFI cleared':
                    events.put(('已清除音箱上的 Wi-Fi 配置。',True))
                    return
                if line.startswith('WIFI fail='):
                    reason=line.split('=',1)[1].split()[0]
                    msg={'join':'连接失败，请检查 2.4 GHz 网络名称和密码。原配置保留。',
                         'playing':'请先暂停音乐，再点连接。',
                         'ntp':'网络已保存，但暂时无法校时。音箱稍后会自动重试。',
                         'storage':'设备无法保存配置，请检查存储空间。',
                         'format':'网络信息格式错误，请重新输入。'}
                    events.put((msg.get(reason,'设备网络初始化失败，请重试。'),True))
                    return
        events.put(('等待设备超时，请检查串口和固件版本。',True))
    except (OSError,serial.SerialException):
        events.put(('USB 串口暂不可用。请关闭串口监视器并重试。',True))

def main():
    app=tk.Tk()
    app.title('像素小店  ·  USB 配网')
    app.resizable(False,False)
    app.option_add('*Font',('Microsoft YaHei UI',10))
    box=ttk.Frame(app,padding=(26,20))
    box.pack(fill='both',expand=True)
    ttk.Label(box,text='连接 Wi-Fi',font=('Microsoft YaHei UI',17,'bold')).pack(anchor='w')
    ttk.Label(box,text='仅支持 2.4 GHz，连接期间请暂停音乐。').pack(anchor='w',pady=(2,16))
    ttk.Label(box,text='网络名称').pack(anchor='w')
    name=ttk.Entry(box,width=40)
    name.pack(fill='x',pady=(4,12))
    ttk.Label(box,text='Wi-Fi 密码').pack(anchor='w')
    pwd=ttk.Entry(box,show='●')
    pwd.pack(fill='x',pady=(4,8))
    status=tk.StringVar(value='通过 USB 发送，密码只保存在音箱上。')
    ttk.Label(box,textvariable=status,wraplength=350,foreground='#365683').pack(anchor='w',pady=8)
    buttons=ttk.Frame(box)
    buttons.pack(fill='x',pady=(6,0))
    def start(clear=False):
        if connect.instate(['disabled']):return
        if clear and not messagebox.askyesno('清除网络','清除音箱上保存的 Wi-Fi？蓝牙配对会保留。'):return
        try:
            frame=b'FORGET\n' if clear else packet(name.get(),pwd.get())
        except ValueError as exc:
            status.set(str(exc))
            return
        pwd.delete(0,tk.END)
        for b in (connect,forget):b.state(['disabled'])
        status.set('正在连接音箱…')
        Thread(target=send,args=(frame,),daemon=True).start()
    def refresh():
        while not events.empty():
            msg,done=events.get()
            status.set(msg)
            if done:
                for b in (connect,forget):b.state(['!disabled'])
        app.after(150,refresh)
    connect=ttk.Button(buttons,text='连接并校时',command=start)
    connect.pack(side='right')
    forget=ttk.Button(buttons,text='清除已保存网络',command=lambda:start(True))
    forget.pack(side='left')
    app.bind('<Return>',lambda _:start())
    name.focus_set()
    refresh()
    app.mainloop()

if __name__=='__main__':
    main()
