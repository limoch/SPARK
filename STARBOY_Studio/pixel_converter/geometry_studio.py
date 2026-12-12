#!/usr/bin/env python3
"""Small desktop UI for converting a drawing into STARBOY morph geometry."""
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
from pathlib import Path
from pixel_to_geometry import convert

class App:
    def __init__(self,root):
        self.root=root; root.title('STARBOY — Pixel to Geometry Studio'); root.geometry('620x330')
        self.image=tk.StringVar(); self.name=tk.StringVar(value='action_play'); self.colors=tk.IntVar(value=8)
        self.output=tk.StringVar()
        box=ttk.Frame(root,padding=16); box.pack(fill='both',expand=True)
        ttk.Label(box,text='Конвертер геометрических поз STARBOY',font=('Segoe UI',15,'bold')).pack(anchor='w')
        ttk.Label(box,text='Картинка станет цветными контурами и точками. Кадры GIF/SBA не создаются.',wraplength=570).pack(anchor='w',pady=(4,14))
        row=ttk.Frame(box); row.pack(fill='x'); ttk.Entry(row,textvariable=self.image).pack(side='left',fill='x',expand=True); ttk.Button(row,text='Выбрать PNG/JPG',command=self.pick).pack(side='left',padx=6)
        ttk.Label(box,text='Имя позы / действия').pack(anchor='w',pady=(12,2)); ttk.Entry(box,textvariable=self.name).pack(fill='x')
        row=ttk.Frame(box); row.pack(fill='x',pady=10); ttk.Label(row,text='Количество цветов:').pack(side='left'); ttk.Spinbox(row,from_=1,to=12,textvariable=self.colors,width=5).pack(side='left',padx=6)
        ttk.Button(box,text='Создать .pose.h',command=self.run).pack(anchor='w',pady=8)
        self.status=tk.StringVar(value='Выбери изображение. Лучше использовать прозрачный фон и контрастные области.')
        ttk.Label(box,textvariable=self.status,wraplength=570).pack(anchor='w',pady=8)
    def pick(self):
        p=filedialog.askopenfilename(filetypes=[('Изображения','*.png *.jpg *.jpeg *.bmp')])
        if p:self.image.set(p); self.name.set(Path(p).stem)
    def run(self):
        if not self.image.get(): messagebox.showwarning('STARBOY','Сначала выбери изображение.'); return
        project_root=Path(__file__).resolve().parents[2]
        generated=project_root/'Firmware'/'STARBOY'/'Generated'
        generated.mkdir(parents=True,exist_ok=True)
        p=filedialog.asksaveasfilename(defaultextension='.pose.h',initialdir=str(generated),initialfile=self.name.get()+'.pose.h',filetypes=[('STARBOY pose header','*.pose.h')])
        if not p:return
        try:
            symbol,layers=convert(self.image.get(),p,self.name.get(),self.colors.get())
            self.status.set(f'Готово: {symbol}; геометрических слоёв: {len(layers)}. Файл: {p}')
            messagebox.showinfo('Готово',f'Создана геометрическая поза: {symbol}\nСлоёв: {len(layers)}\n\nДобавь заголовок в Generated/AssetRegistry.h и назначь имя действию.')
        except Exception as e: messagebox.showerror('Ошибка конвертера',str(e))

if __name__=='__main__': App(tk.Tk()).root.mainloop()
