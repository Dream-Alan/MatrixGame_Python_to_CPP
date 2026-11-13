# main.py
# 线性代数小游戏启动器 - 整合化简、复原、求逆、演示四种模式 (v1.7)
# 提供模式选择、关卡进度保存与恢复、窗口管理功能，支持独立练习模式。
# author: hhjjyy
# version: 1.7
# date: 2026-06-21
# license: MIT
# requires: Python 3.6+, tkinter, json, os, sys, matrix1, matrix2, matrix3, common, help_texts

import tkinter as tk
from tkinter import messagebox, Toplevel, simpledialog
import os
import json
import sys

import simplify_mode
import restore_mode
import inverse_mode
import demo_mode

from help_texts import show_help


class GameLauncher:
    MODE1_MIN = 1
    MODE1_MAX = 18          # 化简模式共 18 关（2阶→10阶）
    MODE2_MIN = 1
    MODE2_MAX = 18          # 复原模式共 18 关（2阶→10阶）

    def __init__(self, master):
        self.master = master
        master.title("线性代数小游戏 - 模式选择")
        master.configure(bg='white')
        master.resizable(True, True)

        # 加载保存的进度（包含设置）
        self.progress = self.load_progress()
        self.settings = self.progress.get("settings", {"fullscreen": False, "show_border": True})

        # 垂直居中容器（容纳所有内容）
        center_frame = tk.Frame(master, bg='white')
        center_frame.place(relx=0.5, rely=0.5, anchor='center')

        # 标题
        tk.Label(center_frame, text="选择游戏模式", font=("Arial", 18, "bold"),
                 bg='white').pack(pady=15)

        # 创建容器用于放置每行的模式按钮和重置按钮
        self.modes_frame = tk.Frame(center_frame, bg='white')
        self.modes_frame.pack(pady=10)

        # 化简模式行
        self.mode1_frame = tk.Frame(self.modes_frame, bg='white')
        self.mode1_frame.pack(pady=6)
        self.reset_mode1_btn = tk.Button(self.mode1_frame, text="↺", font=("Arial", 12),
                                         width=3, command=self.reset_mode1_progress,
                                         bg='#ffcccc', fg='black', relief='raised')
        self.reset_mode1_btn.pack(side='left', padx=(0, 8))
        btn1_text = f"化简模式 (1-{self.MODE1_MAX}关) 当前进度: {self.progress['mode1']}/{self.MODE1_MAX}"
        self.btn_mode1 = tk.Button(self.mode1_frame, text=btn1_text, font=("Arial", 12),
                                   width=30, command=self.start_mode1,
                                   bg='#a8e6cf', fg='black', relief='raised')
        self.btn_mode1.pack(side='left', padx=(0, 10))
        # 练习按钮
        self.practice_mode1_btn = tk.Button(self.mode1_frame, text="练习", font=("Arial", 10),
                                            width=6, command=self.practice_mode1,
                                            bg='#ffff99', fg='black', relief='raised')
        self.practice_mode1_btn.pack(side='left')

        # 复原模式行
        self.mode2_frame = tk.Frame(self.modes_frame, bg='white')
        self.mode2_frame.pack(pady=6)
        self.reset_mode2_btn = tk.Button(self.mode2_frame, text="↺", font=("Arial", 12),
                                         width=3, command=self.reset_mode2_progress,
                                         bg='#ffcccc', fg='black', relief='raised')
        self.reset_mode2_btn.pack(side='left', padx=(0, 8))
        btn2_text = f"复原模式 (1-{self.MODE2_MAX}关) 当前进度: {self.progress['mode2']}/{self.MODE2_MAX}"
        self.btn_mode2 = tk.Button(self.mode2_frame, text=btn2_text, font=("Arial", 12),
                                   width=30, command=self.start_mode2,
                                   bg='#ffd3b5', fg='black', relief='raised')
        self.btn_mode2.pack(side='left', padx=(0, 10))
        self.practice_mode2_btn = tk.Button(self.mode2_frame, text="练习", font=("Arial", 10),
                                            width=6, command=self.practice_mode2,
                                            bg='#ffff99', fg='black', relief='raised')
        self.practice_mode2_btn.pack(side='left')

        # 求逆模式行（单独占一行，无重置）
        self.mode3_frame = tk.Frame(self.modes_frame, bg='white')
        self.mode3_frame.pack(pady=6)
        self.btn_mode3 = tk.Button(self.mode3_frame, text="求逆模式 (自定义矩阵, 1~10阶)", font=("Arial", 12),
                                   width=39, command=self.start_mode3,
                                   bg='#b5d8ff', fg='black', relief='raised')
        self.btn_mode3.pack()

        # 在模式选择界面添加演示模式按钮
        self.mode4_frame = tk.Frame(self.modes_frame, bg='white')
        self.mode4_frame.pack(pady=6)
        self.btn_mode4 = tk.Button(self.mode4_frame, text="演示模式 (自由矩阵)", font=("Arial", 12),
                                width=39, command=self.start_mode4,
                                bg='#c0e0ff', fg='black', relief='raised')
        self.btn_mode4.pack()

        # 全局重置进度按钮
        self.btn_reset = tk.Button(center_frame, text="重置所有进度", font=("Arial", 10),
                                   width=15, command=self.reset_progress,
                                   bg='#ffcccc', fg='black', relief='raised')
        self.btn_reset.pack(pady=15)

        # 说明标签
        tk.Label(center_frame, text="化简：随机矩阵→单位矩阵 | 复原：单位矩阵→目标矩阵 | 求逆：行变换求逆矩阵 | 演示：自由矩阵练习",
                 font=("Arial", 10), bg='white', fg='black').pack(pady=5)

        # 右上角设置按钮（⚙️）
        self.settings_button = tk.Button(master, text="⚙️", font=("Arial", 14),
                                         command=self.open_settings, bg='white', fg='black', bd=1)
        self.settings_button.place(relx=1.0, x=-60, y=10, anchor='ne')

        # 右上角问号按钮
        self.help_button = tk.Button(master, text="?", font=("Arial", 14),
                                     command=self.open_help, bg='white', fg='black', bd=1)
        self.help_button.place(relx=1.0, x=-10, y=10, anchor='ne')

        # 作者与版本信息
        info_label = tk.Label(center_frame, text="作者: hhjjyy  |  版本: 1.7", font=("Arial", 10), bg='white', fg='black')
        info_label.pack(side='bottom', pady=5)

        # 主窗口最大化
        self.maximize_main_window()

    def maximize_main_window(self):
        """将主窗口最大化"""
        self.master.update_idletasks()
        self.master.state('zoomed')

    # ---------- 设置功能 ----------
    def open_settings(self):
        """打开设置窗口"""
        win = Toplevel(self.master)
        win.title("设置")
        win.geometry("300x200")
        win.configure(bg='white')
        win.resizable(False, False)
        win.transient(self.master)
        win.grab_set()

        # 全屏模式
        fullscreen_var = tk.BooleanVar(value=self.settings.get("fullscreen", False))
        tk.Checkbutton(win, text="打开游戏时全屏显示", variable=fullscreen_var,
                       bg='white', fg='black', anchor='w').pack(pady=10, padx=20, anchor='w')

        # 边框显示
        border_var = tk.BooleanVar(value=self.settings.get("show_border", True))
        tk.Checkbutton(win, text="显示数字单元格边框", variable=border_var,
                       bg='white', fg='black', anchor='w').pack(pady=5, padx=20, anchor='w')

        def save_settings():
            self.settings["fullscreen"] = fullscreen_var.get()
            self.settings["show_border"] = border_var.get()
            self.progress["settings"] = self.settings
            self.save_progress()
            win.destroy()
            messagebox.showinfo("设置已保存", "设置已生效，下次打开游戏窗口将应用新设置。")

        tk.Button(win, text="保存", command=save_settings, width=10).pack(pady=20)

    # ---------- 进度文件操作 ----------
    def get_save_path(self):
        if getattr(sys, 'frozen', False):
            base_dir = os.path.dirname(sys.executable)
        else:
            base_dir = os.path.dirname(os.path.abspath(__file__))
        save_path = os.path.join(base_dir, "game_progress.json")
        try:
            with open(save_path, 'a'):
                pass
            return save_path
        except:
            appdata = os.getenv('APPDATA')
            if appdata:
                app_dir = os.path.join(appdata, "LinearAlgebraGame")
                if not os.path.exists(app_dir):
                    os.makedirs(app_dir)
                return os.path.join(app_dir, "game_progress.json")
            else:
                return save_path

    def load_progress(self):
        default = {"mode1": 1, "mode2": 1, "settings": {"fullscreen": False, "show_border": True}}
        path = self.get_save_path()
        if os.path.exists(path):
            try:
                with open(path, 'r', encoding='utf-8') as f:
                    data = json.load(f)
                    if isinstance(data, dict):
                        mode1 = data.get("mode1", 1)
                        mode2 = data.get("mode2", 1)
                        if mode1 < self.MODE1_MIN:
                            mode1 = self.MODE1_MIN
                        if mode1 > self.MODE1_MAX:
                            mode1 = self.MODE1_MAX
                        if mode2 < self.MODE2_MIN:
                            mode2 = self.MODE2_MIN
                        if mode2 > self.MODE2_MAX:
                            mode2 = self.MODE2_MAX
                        settings = data.get("settings", {"fullscreen": False, "show_border": True})
                        return {"mode1": mode1, "mode2": mode2, "settings": settings}
            except:
                pass
        return default

    def save_progress(self):
        path = self.get_save_path()
        try:
            with open(path, 'w', encoding='utf-8') as f:
                json.dump(self.progress, f)
        except:
            messagebox.showerror("错误", "无法保存进度，请检查文件夹权限")

    # ---------- 进度更新 ----------
    def update_mode1_progress(self, new_total):
        if self.MODE1_MIN <= new_total <= self.MODE1_MAX:
            self.progress["mode1"] = new_total
        else:
            self.progress["mode1"] = self.MODE1_MIN if new_total < self.MODE1_MIN else self.MODE1_MAX
        self.save_progress()
        self.btn_mode1.config(text=f"化简模式 (1-{self.MODE1_MAX}关) 当前进度: {self.progress['mode1']}/{self.MODE1_MAX}")

    def update_mode2_progress(self, new_total):
        if self.MODE2_MIN <= new_total <= self.MODE2_MAX:
            self.progress["mode2"] = new_total
        else:
            self.progress["mode2"] = self.MODE2_MIN if new_total < self.MODE2_MIN else self.MODE2_MAX
        self.save_progress()
        self.btn_mode2.config(text=f"复原模式 (1-{self.MODE2_MAX}关) 当前进度: {self.progress['mode2']}/{self.MODE2_MAX}")

    # ---------- 重置功能 ----------
    def reset_mode1_progress(self):
        if messagebox.askyesno("确认重置", "确定要重置化简模式的进度吗？将回到第1关。"):
            self.progress["mode1"] = self.MODE1_MIN
            self.save_progress()
            self.btn_mode1.config(text=f"化简模式 (1-{self.MODE1_MAX}关) 当前进度: {self.MODE1_MIN}/{self.MODE1_MAX}")
            messagebox.showinfo("重置成功", "化简模式进度已重置为第1关")

    def reset_mode2_progress(self):
        if messagebox.askyesno("确认重置", "确定要重置复原模式的进度吗？将回到第1关。"):
            self.progress["mode2"] = self.MODE2_MIN
            self.save_progress()
            self.btn_mode2.config(text=f"复原模式 (1-{self.MODE2_MAX}关) 当前进度: {self.MODE2_MIN}/{self.MODE2_MAX}")
            messagebox.showinfo("重置成功", "复原模式进度已重置为第1关")

    def reset_progress(self):
        if messagebox.askyesno("确认重置", "确定要重置所有游戏进度吗？"):
            self.progress = {"mode1": self.MODE1_MIN, "mode2": self.MODE2_MIN,
                             "settings": self.settings}
            self.save_progress()
            self.btn_mode1.config(text=f"化简模式 (1-{self.MODE1_MAX}关) 当前进度: {self.MODE1_MIN}/{self.MODE1_MAX}")
            self.btn_mode2.config(text=f"复原模式 (1-{self.MODE2_MAX}关) 当前进度: {self.MODE2_MIN}/{self.MODE2_MAX}")
            messagebox.showinfo("重置成功", "所有进度已重置为第1关")

    # ---------- 练习模式 ----------
    def practice_mode1(self):
        """化简模式独立练习"""
        n = simpledialog.askinteger("练习阶数", "请输入矩阵阶数 (1~10):", minvalue=1, maxvalue=10, parent=self.master)
        if n is None:
            return
        self.master.withdraw()
        practice_win = Toplevel(self.master)
        practice_win.title(f"化简模式练习 - {n}阶矩阵")
        practice_win.configure(bg='white')
        practice_win.protocol("WM_DELETE_WINDOW", lambda: self.on_practice_close(practice_win))

        game = simplify_mode.SimplifyGame(practice_win, n=n, settings=self.settings, practice=True)

        if self.settings.get("fullscreen", False):
            practice_win.attributes('-fullscreen', True)
            practice_win.bind('<Escape>', lambda e: practice_win.attributes('-fullscreen', False))
        else:
            practice_win.update_idletasks()
            practice_win.state('zoomed')

        # 练习模式不需要外部进度更新，胜利后直接关闭窗口
        original_check_win = game.check_win

        def custom_check_win():
            result = original_check_win()
            if result:
                practice_win.destroy()
            return result

        game.check_win = custom_check_win

        back_btn = tk.Button(practice_win, text="返回主界面", font=("Arial", 9),
                             command=lambda: self.on_practice_close(practice_win))
        back_btn.place(relx=0.95, rely=0.95, anchor='se')

    def practice_mode2(self):
        """复原模式独立练习"""
        n = simpledialog.askinteger("练习阶数", "请输入矩阵阶数 (1~10):", minvalue=1, maxvalue=10, parent=self.master)
        if n is None:
            return
        self.master.withdraw()
        practice_win = Toplevel(self.master)
        practice_win.title(f"复原模式练习 - {n}阶矩阵")
        practice_win.configure(bg='white')
        practice_win.protocol("WM_DELETE_WINDOW", lambda: self.on_practice_close(practice_win))

        game = restore_mode.RestoreGame(practice_win, n=n, settings=self.settings, practice=True)

        if self.settings.get("fullscreen", False):
            practice_win.attributes('-fullscreen', True)
            practice_win.bind('<Escape>', lambda e: practice_win.attributes('-fullscreen', False))
        else:
            practice_win.update_idletasks()
            practice_win.state('zoomed')

        original_check_win = game.check_win

        def custom_check_win():
            result = original_check_win()
            if result:
                practice_win.destroy()
            return result

        game.check_win = custom_check_win

        back_btn = tk.Button(practice_win, text="返回主界面", font=("Arial", 9),
                             command=lambda: self.on_practice_close(practice_win))
        back_btn.place(relx=0.95, rely=0.95, anchor='se')

    def on_practice_close(self, win):
        """练习窗口关闭时恢复主窗口并最大化"""
        win.destroy()
        self.master.deiconify()
        self.maximize_main_window()

    # ---------- 正常模式（带进度）----------
    def start_mode1(self, current_pass=None):
        if current_pass is None:
            current_pass = self.progress["mode1"]
        if current_pass > self.MODE1_MAX:
            self.maximize_main_window()
            messagebox.showinfo("恭喜", "已完成所有化简关卡！")
            return
        n = 2 + ((current_pass - 1) // 2)
        if n > 10:
            n = 10
        self.master.withdraw()
        mode1_win = Toplevel(self.master)
        mode1_win.title(f"化简模式 - {n}阶矩阵化为单位矩阵")
        mode1_win.configure(bg='white')
        mode1_win.protocol("WM_DELETE_WINDOW", lambda: self.on_game_close(mode1_win))

        game = simplify_mode.SimplifyGame(mode1_win, n=n, settings=self.settings, practice=False)

        if self.settings.get("fullscreen", False):
            mode1_win.attributes('-fullscreen', True)
            mode1_win.bind('<Escape>', lambda e: mode1_win.attributes('-fullscreen', False))
        else:
            mode1_win.update_idletasks()
            mode1_win.state('zoomed')

        original_check_win = game.check_win

        def custom_check_win():
            result = original_check_win()
            if result:
                new_total = current_pass + 1
                self.update_mode1_progress(new_total)
                mode1_win.destroy()
                if new_total <= self.MODE1_MAX:
                    self.master.after(10, lambda: self.start_mode1(current_pass=new_total))
                else:
                    self.maximize_main_window()
            return result

        game.check_win = custom_check_win

        back_btn = tk.Button(mode1_win, text="返回主界面", font=("Arial", 9),
                             command=lambda: self.on_game_close(mode1_win))
        back_btn.place(relx=0.95, rely=0.95, anchor='se')

    def start_mode2(self, current_pass=None):
        if current_pass is None:
            current_pass = self.progress["mode2"]
        if current_pass > self.MODE2_MAX:
            self.maximize_main_window()
            messagebox.showinfo("恭喜", "已完成所有复原关卡！")
            return
        n = 2 + ((current_pass - 1) // 2)
        if n > 10:
            n = 10
        self.master.withdraw()
        mode2_win = Toplevel(self.master)
        mode2_win.title(f"复原模式 - {n}阶矩阵恢复目标矩阵")
        mode2_win.configure(bg='white')
        mode2_win.protocol("WM_DELETE_WINDOW", lambda: self.on_game_close(mode2_win))

        game = restore_mode.RestoreGame(mode2_win, n=n, settings=self.settings, practice=False)

        if self.settings.get("fullscreen", False):
            mode2_win.attributes('-fullscreen', True)
            mode2_win.bind('<Escape>', lambda e: mode2_win.attributes('-fullscreen', False))
        else:
            mode2_win.update_idletasks()
            mode2_win.state('zoomed')

        original_check_win = game.check_win

        def custom_check_win():
            result = original_check_win()
            if result:
                new_total = current_pass + 1
                self.update_mode2_progress(new_total)
                mode2_win.destroy()
                if new_total <= self.MODE2_MAX:
                    self.master.after(10, lambda: self.start_mode2(current_pass=new_total))
                else:
                    self.maximize_main_window()
            return result

        game.check_win = custom_check_win

        back_btn = tk.Button(mode2_win, text="返回主界面", font=("Arial", 9),
                             command=lambda: self.on_game_close(mode2_win))
        back_btn.place(relx=0.95, rely=0.95, anchor='se')

    def start_mode3(self):
        self.master.withdraw()
        inverse_mode.start_custom_game(main_window=self.master, settings=self.settings)

    def start_mode4(self):
        self.master.withdraw()
        demo_mode.start_demo_mode(main_window=self.master, settings=self.settings)
    
    def on_game_close(self, game_win):
        """游戏窗口关闭时，重新显示主窗口并最大化"""
        game_win.destroy()
        self.master.deiconify()
        self.maximize_main_window()

    def open_help(self):
        show_help(self.master, "main")


if __name__ == "__main__":
    root = tk.Tk()
    app = GameLauncher(root)
    root.mainloop()