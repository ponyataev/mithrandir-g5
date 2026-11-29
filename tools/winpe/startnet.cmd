@echo off
wpeinit
rem LG G5: load the Snapdragon 820 BSP drivers staged by tools/g5-drivers.py
for %%d in (C D E F G H I J K L M N O P Q R S T U V W Y Z) do if exist %%d:\drivers\load.cmd call %%d:\drivers\load.cmd
