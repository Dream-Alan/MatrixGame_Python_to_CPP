# -*- coding: utf-8 -*-
# 线性代数小游戏 - 主程序（模式选择启动器）
# ?AMBIGUOUS: 原文件第 1-9 行、以及下文所有只含 '#' 的行，都是不产生任何字节码的行
# （空行或注释行），其原文无法从字节码中恢复；这里用 '#' 占位，只为让重建行号与原文件对齐。
#
#
#
#
#
import tkinter as tk
from tkinter import messagebox, Toplevel
import os
import json
import sys
#
#
import matrix1
import matrix2
import matrix3
#
#
class GameLauncher:
    def __init__(self, master):
        self.master = master
        master.title('线性代数小游戏 - 模式选择')
        master.geometry('400x280')
        master.configure(bg='white')
        master.resizable(False, False)
        #
        #
        self.progress = self.load_progress()
        #
        #
        tk.Label(master, text='选择游戏模式', font=('Arial', 16, 'bold'),
                 bg='white').pack(pady=10)
        #
        #
        self.modes_frame = tk.Frame(master, bg='white')
        self.modes_frame.pack(pady=5)
        #
        #
        self.mode1_frame = tk.Frame(self.modes_frame, bg='white')
        self.mode1_frame.pack(pady=4)
        self.reset_mode1_btn = tk.Button(self.mode1_frame, text='↺', font=('Arial', 10),
                                         width=3, command=self.reset_mode1_progress,
                                         bg='#ffcccc', fg='black', relief='raised')
        self.reset_mode1_btn.pack(side='left', padx=(0, 8))
        btn1_text = f'化简模式 (1-30关) 当前进度: {self.progress["mode1"]}/30'
        self.btn_mode1 = tk.Button(self.mode1_frame, text=btn1_text, font=('Arial', 10),
                                   width=28, command=self.start_mode1,
                                   bg='#a8e6cf', fg='black', relief='raised')
        self.btn_mode1.pack(side='left')
        #
        #
        self.mode2_frame = tk.Frame(self.modes_frame, bg='white')
        self.mode2_frame.pack(pady=4)
        self.reset_mode2_btn = tk.Button(self.mode2_frame, text='↺', font=('Arial', 10),
                                         width=3, command=self.reset_mode2_progress,
                                         bg='#ffcccc', fg='black', relief='raised')
        self.reset_mode2_btn.pack(side='left', padx=(0, 8))
        display_pass = self.progress['mode2'] - 30
        btn2_text = f'复原模式 (31-60关) 当前进度: {display_pass}/30'
        self.btn_mode2 = tk.Button(self.mode2_frame, text=btn2_text, font=('Arial', 10),
                                   width=28, command=self.start_mode2,
                                   bg='#ffd3b5', fg='black', relief='raised')
        self.btn_mode2.pack(side='left')
        #
        #
        self.mode3_frame = tk.Frame(self.modes_frame, bg='white')
        self.mode3_frame.pack(pady=4)
        self.btn_mode3 = tk.Button(self.mode3_frame, text='求逆模式 (自定义矩阵)', font=('Arial', 10),
                                   width=28, command=self.start_mode3,
                                   bg='#b5d8ff', fg='black', relief='raised')
        self.btn_mode3.pack()
        #
        #
        self.btn_reset = tk.Button(master, text='重置所有进度', font=('Arial', 9),
                                   width=15, command=self.reset_progress,
                                   bg='#ffcccc', fg='black', relief='raised')
        self.btn_reset.pack(pady=10)
        #
        #
        tk.Label(master, text='化简：将随机矩阵化为单位矩阵\n'
                              '复原：将单位矩阵变为目标矩阵\n'
                              '求逆：通过行变换求逆矩阵',
                 font=('Arial', 8), bg='white', fg='gray').pack(pady=5)  # ?AMBIGUOUS: 第 83-85 行 text= 的书写形式（拆行字面量 / 三引号字符串 / 单行字符串加空行）无法从字节码区分
    #
    def get_save_path(self):
        """获取保存文件的路径（优先程序所在目录，否则用户AppData）"""
        if getattr(sys, 'frozen', False):
            base_dir = os.path.dirname(sys.executable)
        else:
            base_dir = os.path.dirname(os.path.abspath(__file__))
        save_path = os.path.join(base_dir, 'game_progress.json')
        try:
            with open(save_path, 'a'):
                pass
            return save_path
        except:
            appdata = os.getenv('APPDATA')
            if appdata:
                app_dir = os.path.join(appdata, 'LinearAlgebraGame')
                if not os.path.exists(app_dir):
                    os.makedirs(app_dir)
                return os.path.join(app_dir, 'game_progress.json')
            #
            return save_path
    #
    def load_progress(self):
        """加载保存的进度，返回字典 {mode1: int, mode2: int}"""
        default = {'mode1': 1, 'mode2': 31}
        path = self.get_save_path()
        if os.path.exists(path):
            try:
                with open(path, 'r', encoding='utf-8') as f:
                    data = json.load(f)
                    if isinstance(data, dict):
                        return {k: int(v) for k, v in data.items()}
            except:
                pass
        return default
    #
    def save_progress(self):
        """保存当前进度"""
        path = self.get_save_path()
        try:
            with open(path, 'w', encoding='utf-8') as f:
                json.dump(self.progress, f)
        except:
            messagebox.showerror('错误', '无法保存进度，请检查文件夹权限')
    #
    def update_mode1_progress(self, new_total):
        """更新化简模式总通关次数（1~30）"""
        if 1 <= new_total <= 30:
            self.progress['mode1'] = new_total
        else:
            self.progress['mode1'] = 1 if new_total < 1 else 30
        self.save_progress()
        self.btn_mode1.config(text=f'化简模式 (1-30关) 当前进度: {self.progress["mode1"]}/30')
    #
    def update_mode2_progress(self, new_total):
        """更新复原模式总通关次数（31~60）"""
        if 31 <= new_total <= 60:
            self.progress['mode2'] = new_total
        else:
            self.progress['mode2'] = 31 if new_total < 31 else 60
        self.save_progress()
        display_pass = self.progress['mode2'] - 30
        self.btn_mode2.config(text=f'复原模式 (31-60关) 当前进度: {display_pass}/30')
    #
    def reset_mode1_progress(self):
        """单独重置化简模式进度为第1关"""
        if messagebox.askyesno('确认重置', '确定要重置化简模式的进度吗？将回到第1关。'):
            self.progress['mode1'] = 1
            self.save_progress()
            self.btn_mode1.config(text='化简模式 (1-30关) 当前进度: 1/30')
            messagebox.showinfo('重置成功', '化简模式进度已重置为第1关')
    #
    def reset_mode2_progress(self):
        """单独重置复原模式进度为第31关"""
        if messagebox.askyesno('确认重置', '确定要重置复原模式的进度吗？将回到第31关。'):
            self.progress['mode2'] = 31
            self.save_progress()
            self.btn_mode2.config(text='复原模式 (31-60关) 当前进度: 1/30')
            messagebox.showinfo('重置成功', '复原模式进度已重置为第31关')
    #
    def reset_progress(self):
        """重置所有进度为初始值"""
        if messagebox.askyesno('确认重置', '确定要重置所有游戏进度吗？'):
            self.progress = {'mode1': 1, 'mode2': 31}
            self.save_progress()
            self.btn_mode1.config(text='化简模式 (1-30关) 当前进度: 1/30')
            self.btn_mode2.config(text='复原模式 (31-60关) 当前进度: 1/30')
            messagebox.showinfo('重置成功', '所有进度已重置为第1关')
    #
    def start_mode1(self, current_pass=None):
        """启动化简模式，current_pass 为当前已通关次数（1~30）"""
        if current_pass is None:
            current_pass = self.progress['mode1']
        #
        if current_pass > 30:
            self.master.deiconify()
            messagebox.showinfo('恭喜', '已完成所有化简关卡！')
            return
        #
        #
        n = 2 + (current_pass - 1) // 2
        if n > 15:
            n = 15
        self.master.withdraw()
        mode1_win = Toplevel(self.master)
        mode1_win.title(f'化简模式 - {n}阶矩阵化为单位矩阵')
        #
        mode1_win.geometry('400x400')
        mode1_win.configure(bg='white')
        mode1_win.protocol('WM_DELETE_WINDOW', lambda: self.on_game_close(mode1_win))
        #
        game = matrix1.LinearAlgebraGame(mode1_win, n=n)
        #
        original_check_win = game.check_win
        #
        def custom_check_win():
            result = original_check_win()
            if result:
                new_total = current_pass + 1
                self.update_mode1_progress(new_total)
                mode1_win.destroy()
                #
                self.master.after(10, lambda: self.start_mode1(current_pass=new_total))
            return result
        #
        game.check_win = custom_check_win
        #
        back_btn = tk.Button(mode1_win, text='返回主界面', font=('Arial', 9),
                             command=lambda: self.on_game_close(mode1_win))
        back_btn.place(relx=0.95, rely=0.95, anchor='se')
    #
    def start_mode2(self, current_pass=None):
        """启动复原模式，current_pass 为当前已通关次数（31~60）"""
        if current_pass is None:
            current_pass = self.progress['mode2']
        #
        if current_pass > 60:
            self.master.deiconify()
            messagebox.showinfo('恭喜', '已完成所有复原关卡！')
            return
        #
        n = 2 + (current_pass - 31) // 2
        if n > 15:
            n = 15
        self.master.withdraw()
        mode2_win = Toplevel(self.master)
        mode2_win.title(f'复原模式 - {n}阶矩阵恢复目标矩阵')
        mode2_win.geometry('500x400')
        mode2_win.configure(bg='white')
        mode2_win.protocol('WM_DELETE_WINDOW', lambda: self.on_game_close(mode2_win))
        #
        game = matrix2.LinearAlgebraGame(mode2_win, n=n)
        #
        original_check_win = game.check_win
        #
        def custom_check_win():
            result = original_check_win()
            if result:
                new_total = current_pass + 1
                self.update_mode2_progress(new_total)
                mode2_win.destroy()
                self.master.after(10, lambda: self.start_mode2(current_pass=new_total))
            return result
        #
        game.check_win = custom_check_win
        #
        back_btn = tk.Button(mode2_win, text='返回主界面', font=('Arial', 9),
                             command=lambda: self.on_game_close(mode2_win))
        back_btn.place(relx=0.95, rely=0.95, anchor='se')
    #
    def start_mode3(self):
        """启动求逆模式，无需关卡进度"""
        self.master.withdraw()
        #
        matrix3.start_custom_game(main_window=self.master)
    #
    def on_game_close(self, game_win):
        """游戏窗口关闭时，重新显示主窗口"""
        game_win.destroy()
        self.master.deiconify()
#
#
if __name__ == '__main__':
    root = tk.Tk()
    app = GameLauncher(root)
    root.mainloop()
