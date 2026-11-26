# fickel0/vektor

> [!NOTE] 
> This is coursework for Computer Engineering at UFPel. It's educational. You will find a lot of Brazilian Portuguese.

> [!WARNING]
> Linux only. It uses C11 `threads.h` and links against X11.

A vector sum calculator in C. You type commands in the terminal and the vectors, along with their resultant, are drawn in a window as you go. My colleague and I built it with [raylib](https://www.raylib.com/).

```
set a 3,4
$color blue
set b 5<30
$color green
set c -2,1
```

![The window showing vectors a, b and c from the origin, each with its label and coordinates, plus their resultant in black.](screenshot.png)

*The commands above.*

Vectors are stored in a doubly linked list, and the pixel data for drawing is rebuilt from it each time something changes. One thread reads stdin and another runs raylib, sharing a mutex and a dirty flag, so closing the window doesn't end the program and `$window` reopens it. You can `save` your vectors to a file and `load` them later. Type `help` for every command.

**Build and run it with `make run`.** The first build downloads and compiles raylib, so you need `git`, a C compiler and the X11 headers.
