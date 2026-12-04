/* SPDX-License-Identifier: GPL-2.0-only */
#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <time.h>
#include "x11-wire.h"
#include "apps-font.h"

#define WIDTH 256
#define HEIGHT 192
#define ROW_BYTES (WIDTH / 8)
#define FILE_ROWS 11
#define TERM_COLS 41
#define TERM_ROWS 18
#define PACKAGES "/mnt/sd/linux/Packages"
#ifdef DSLINUX_EMBEDDED_APPS
#define ASH_FILE "/bin/ash"
#define HOME_DIR "/linux/DS"
#else
#define ASH_FILE PACKAGES "/txash"
#define HOME_DIR "/mnt/sd/linux/DS"
#endif
#define BROWSE_HOME "/mnt/sd/linux/DS"

enum View { SELECTOR, FILES, TERMINAL, SNAKE };
static enum View view;
static unsigned char frame[HEIGHT][ROW_BYTES], previous[HEIGHT][ROW_BYTES];
static int server_fd = -1, framebuffer_fd = -1, gamepad = -1, keyboard = -1;
static pid_t server_pid = -1;
static const char *server_path;
static int stopped, return_to_shell, framebuffer_repaint;
#ifdef DSLINUX_FB_ONLY
static const int framebuffer_only = 1;
#else
static const int framebuffer_only = 0;
#endif
static int changed = 1, pick, file_top, file_count, viewing, page;
static int hat_x, hat_y;
static uint32_t window, graphics, black, white;
static unsigned depth;
static char directory[384] = BROWSE_HOME, selected_path[640];
static char file_names[FILE_ROWS][256];
static struct termios saved_keyboard;
static int keyboard_raw;
static char lines[TERM_ROWS][TERM_COLS + 1], line[TERM_COLS + 1];
static int line_len, line_pos, term_row, term_col, shell_in = -1, shell_out = -1;
static pid_t shell_pid = -1;

static void box(int x, int y, int w, int h, int color)
{
    for (int iy = y; iy < y + h && iy < HEIGHT; ++iy) {
        for (int ix = x; ix < x + w && ix < WIDTH; ++ix) {
            unsigned char bit = 1u << (ix & 7);
            if (ix >= 0 && iy >= 0) {
                if (color)
                    frame[iy][ix / 8] |= bit;
                else
                    frame[iy][ix / 8] &= ~bit;
            }
        }
    }
}

static void text(int x, int y, const char *s, int color)
{
    for (; *s && x + 5 < WIDTH; ++s, x += 6) {
        unsigned c = (unsigned char)*s;
        if (c < 32 || c > 126)
            c = '?';
        for (int r = 0; r < 8; ++r)
            for (int col = 0; col < 5; ++col)
                if (apps_font[c - 32][r] & (1u << col))
                    box(x + col, y + r, 1, 1, color);
    }
}

static void header(const char *title, const char *hint)
{
    box(0, 0, WIDTH, 17, 1);
    text(6, 4, title, 0);
    text(6, 181, hint, 1);
}

static int paint(void)
{
    enum { STRIP = 4 };
    const unsigned char sync[4] = {43, 0, 1};
    unsigned char image[24 + STRIP * WIDTH * 2] = {72, 2};
    unsigned char reply[32];
    put32(image + 4, window);
    put32(image + 8, graphics);
    put16(image + 12, WIDTH);
    image[21] = depth;

    for (int y = 0; y < HEIGHT;) {
        if (!memcmp(frame[y], previous[y], ROW_BYTES)) {
            ++y;
            continue;
        }
        int rows = 1;
        while (rows < STRIP && y + rows < HEIGHT &&
               memcmp(frame[y + rows], previous[y + rows], ROW_BYTES))
            ++rows;
        int bytes = 24 + rows * WIDTH * 2;
        put16(image + 2, bytes / 4);
        put16(image + 14, rows);
        put16(image + 18, y);
        for (int r = 0; r < rows; ++r)
            for (int x = 0; x < WIDTH; ++x)
                put16(image + 24 + (r * WIDTH + x) * 2,
                      frame[y + r][x / 8] & (1u << (x & 7)) ? white : black);
        if (send_all(server_fd, image, bytes) || send_all(server_fd, sync, sizeof(sync)) ||
            receive_all(server_fd, reply, sizeof(reply)) || reply[0] != 1)
            return -1;
        memcpy(previous[y], frame[y], rows * ROW_BYTES);
        y += rows;
    }
    return 0;
}

static int open_window(void)
{
    const unsigned char greeting[12] = {'l', 0, 11};
    unsigned char prefix[8], setup[2048], create[32] = {1, 0, 8};
    unsigned char map[8] = {8, 0, 2}, gc[16] = {55, 0, 4}, sync[4] = {43, 0, 1}, reply[32];
    unsigned bytes, root;
    if (send_all(server_fd, greeting, sizeof(greeting)) ||
        receive_all(server_fd, prefix, sizeof(prefix)) || prefix[0] != 1)
        return -1;
    bytes = get16(prefix + 6) * 4U;
    if (bytes < 32 || bytes > sizeof(setup) || receive_all(server_fd, setup, bytes))
        return -1;
    root = 32 + ((get16(setup + 16) + 3U) & ~3U) + 8U * setup[21];
    if (!setup[20] || root + 40 > bytes)
        return -1;

    window = get32(setup + 4) | (get32(setup + 8) & 1);
    graphics = get32(setup + 4) | (get32(setup + 8) & 2);
    depth = setup[root + 38];
    if (depth != 15 || setup[22] != 0)
        return -1;
    white = get32(setup + root + 8);
    black = get32(setup + root + 12);
    put32(create + 4, window);
    put32(create + 8, get32(setup + root));
    put16(create + 16, WIDTH);
    put16(create + 18, HEIGHT);
    put16(create + 22, 1);
    put32(map + 4, window);
    put32(gc + 4, graphics);
    put32(gc + 8, window);
    return send_all(server_fd, create, sizeof(create)) ||
        send_all(server_fd, map, sizeof(map)) || send_all(server_fd, gc, sizeof(gc)) ||
        send_all(server_fd, sync, sizeof(sync)) ||
        receive_all(server_fd, reply, sizeof(reply)) || reply[0] != 1 ? -1 : 0;
}

static void stop_server(void)
{
    if (server_fd >= 0)
        close(server_fd);
    server_fd = -1;
    if (server_pid > 0) {
        kill(server_pid, SIGTERM);
        while (waitpid(server_pid, NULL, 0) < 0 && errno == EINTR)
            ;
        server_pid = -1;
    }
}

static int start_server(void)
{
    char *const args[] = {(char *)server_path, ":0", "-ac", "-noreset", "-br",
                           "-fp", "built-ins", NULL};
    server_pid = vfork();
    if (!server_pid) {
        execv(args[0], args);
        _exit(127);
    }
    if (server_pid < 0)
        return -1;

    server_fd = connect_local(server_pid);
    if (server_fd < 0 || open_window()) {
        stop_server();
        return -1;
    }
    memset(previous, 0, sizeof(previous));
    return 0;
}

static int open_framebuffer(void)
{
    struct fb_var_screeninfo mode;
    struct fb_fix_screeninfo fixed;
    int fd = open("/dev/fb0", O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &mode) ||
        ioctl(fd, FBIOGET_FSCREENINFO, &fixed) ||
        mode.xres != WIDTH || mode.yres != HEIGHT ||
        mode.bits_per_pixel != 16 || fixed.line_length != WIDTH * 2) {
        close(fd);
        errno = EINVAL;
        return -1;
    }
    framebuffer_repaint = 1;
    return fd;
}

static int paint_framebuffer(void)
{
    unsigned char pixels[WIDTH * 2];
    for (int y = 0; y < HEIGHT; ++y) {
        if (!framebuffer_repaint && !memcmp(frame[y], previous[y], ROW_BYTES))
            continue;
        for (int x = 0; x < WIDTH; ++x)
            put16(pixels + x * 2,
                  frame[y][x / 8] & (1u << (x & 7)) ? white : black);
        size_t done = 0;
        while (done < sizeof(pixels)) {
            ssize_t n = pwrite(framebuffer_fd, pixels + done, sizeof(pixels) - done,
                               y * sizeof(pixels) + done);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                return -1;
            done += n;
        }
        memcpy(previous[y], frame[y], ROW_BYTES);
    }
    framebuffer_repaint = 0;
    return 0;
}

static void read_file_page(void)
{
    file_count = 0;
    DIR *dir = opendir(directory);
    if (!dir)
        return;

    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        int row = file_count++ - file_top;
        if (row >= 0 && row < FILE_ROWS)
            memcpy(file_names[row], entry->d_name, strlen(entry->d_name) + 1);
    }
    closedir(dir);
}

static void list_files(void)
{
    pick = file_top = 0;
    read_file_page();
}

static void browse_parent(void)
{
    if (viewing) {
        viewing = 0;
        return;
    }
    if (strcmp(directory, "/mnt/sd")) {
        char *slash = strrchr(directory, '/');
        if (slash && slash > directory)
            *slash = 0;
        list_files();
    }
}

static void select_file(void)
{
    if (!file_count || viewing)
        return;
    snprintf(selected_path, sizeof(selected_path), "%s/%s", directory, file_names[pick - file_top]);
    struct stat info;
    if (stat(selected_path, &info))
        return;
    if (S_ISDIR(info.st_mode)) {
        if (strlen(selected_path) < sizeof(directory)) {
            strcpy(directory, selected_path);
            list_files();
        }
    } else if (S_ISREG(info.st_mode)) {
        viewing = 1;
        page = 0;
    }
}

static void draw_files(void)
{
    header("FILES", "A OPEN  B CLOSE  X BACK  Y REFRESH");
    if (viewing) {
        FILE *file = fopen(selected_path, "r");
        char row[43];
        text(7, 24, file_names[pick - file_top], 1);
        if (!file) {
            text(7, 44, "Unable to open file.", 1);
            return;
        }
        for (int i = 0; i < (page + 1) * FILE_ROWS && fgets(row, sizeof(row), file); ++i) {
            if (i < page * FILE_ROWS)
                continue;
            row[strcspn(row, "\r\n")] = 0;
            text(6, 39 + (i % FILE_ROWS) * 12, row, 1);
        }
        fclose(file);
        return;
    }
    text(6, 22, directory[7] ? directory + 7 : "/", 1);
    if (!file_count)
        text(12, 46, "(empty or unavailable)", 1);
    for (int row = 0; row < FILE_ROWS && file_top + row < file_count; ++row) {
        int i = file_top + row;
        int y = 36 + row * 12;
        text(5, y, pick == i ? ">" : " ", 1);
        text(17, y, file_names[row], 1);
    }
}

static void append(char c)
{
    if (c == '\r')
        return;
    if (c == '\n' || term_col == TERM_COLS) {
        term_col = 0;
        if (++term_row == TERM_ROWS) {
            memmove(lines[0], lines[1], (TERM_ROWS - 1) * sizeof(lines[0]));
            --term_row;
            memset(lines[term_row], 0, sizeof(lines[0]));
        }
        if (c == '\n')
            return;
    }
    if (c >= 32 && c <= 126) {
        lines[term_row][term_col++] = c;
        lines[term_row][term_col] = 0;
    }
}

static void output(const char *s)
{
    while (*s)
        append(*s++);
}

static void close_shell(void)
{
    if (keyboard_raw) {
        tcsetattr(keyboard, TCSANOW, &saved_keyboard);
        keyboard_raw = 0;
    }
    if (keyboard >= 0)
        close(keyboard);
    if (shell_in >= 0)
        close(shell_in);
    if (shell_out >= 0)
        close(shell_out);
    keyboard = shell_in = shell_out = -1;
    if (shell_pid > 0) {
        kill(-shell_pid, SIGKILL);
        while (waitpid(shell_pid, NULL, 0) < 0 && errno == EINTR)
            ;
        shell_pid = -1;
    }
}

static int start_shell(void)
{
    int input[2], output_pipe[2];
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attrs;
    char *const args[] = {"ash", "-i", NULL};
    char *const env[] = {"HOME=" HOME_DIR, "PATH=/bin:" PACKAGES, "TERM=dumb", "PS1=", "PS2=", "DSLINUX_GUI_TERMINAL=1", NULL};
    if (access(ASH_FILE, X_OK) || pipe2(input, O_CLOEXEC))
        return -1;
    if (pipe2(output_pipe, O_CLOEXEC)) {
        close(input[0]);
        close(input[1]);
        return -1;
    }
    int error = posix_spawn_file_actions_init(&actions);
    if (!error) {
        error = posix_spawn_file_actions_adddup2(&actions, input[0], STDIN_FILENO);
        if (!error)
            error = posix_spawn_file_actions_adddup2(&actions, output_pipe[1], STDOUT_FILENO);
        if (!error)
            error = posix_spawn_file_actions_adddup2(&actions, output_pipe[1], STDERR_FILENO);
        if (!error && !(error = posix_spawnattr_init(&attrs))) {
            error = posix_spawnattr_setflags(&attrs, POSIX_SPAWN_SETPGROUP);
            if (!error)
                error = posix_spawnattr_setpgroup(&attrs, 0);
            if (!error)
                error = posix_spawn(&shell_pid, ASH_FILE, &actions, &attrs, args, env);
            posix_spawnattr_destroy(&attrs);
        }
        posix_spawn_file_actions_destroy(&actions);
    }
    close(input[0]);
    close(output_pipe[1]);
    if (error) {
        close(input[1]);
        close(output_pipe[0]);
        shell_pid = -1;
        return -1;
    }
    shell_in = input[1];
    shell_out = output_pipe[0];
    return 0;
}

static void open_terminal(void)
{
    struct termios raw;
    memset(lines, 0, sizeof(lines));
    term_row = term_col = line_len = line_pos = 0;
    line[0] = 0;
    keyboard = open("/dev/ttyds0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (keyboard < 0)
        keyboard = open("/dev/console", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (keyboard >= 0 && !tcgetattr(keyboard, &saved_keyboard)) {
        raw = saved_keyboard;
        cfmakeraw(&raw);
        keyboard_raw = !tcsetattr(keyboard, TCSANOW, &raw);
    }
    if (!framebuffer_only) {
        framebuffer_fd = open_framebuffer();
        if (framebuffer_fd >= 0)
            stop_server();
    }
    if (framebuffer_fd < 0 || start_shell())
        output("DS terminal. Type help.\n");
    else
        output("BusyBox ash\n");
    if (keyboard < 0)
        output("Touch keyboard unavailable.\n");
}

static void small_shell(char *command)
{
    char *arg = strchr(command, ' ');
    if (arg) {
        *arg++ = 0;
        while (*arg == ' ')
            ++arg;
    }
    if (!strcmp(command, "help")) {
        output("help, ls, cd, pwd, cat, echo, clear\n");
    } else if (!strcmp(command, "pwd")) {
        char cwd[384];
        output(getcwd(cwd, sizeof(cwd)) ? cwd : "(unavailable)");
        append('\n');
    } else if (!strcmp(command, "cd")) {
        if (chdir(arg && *arg ? arg : HOME_DIR))
            output("Cannot open directory.\n");
    } else if (!strcmp(command, "ls")) {
        DIR *dir = opendir(arg && *arg ? arg : ".");
        if (!dir) {
            output("Cannot open directory.\n");
            return;
        }
        struct dirent *entry;
        while ((entry = readdir(dir))) {
            if (entry->d_name[0] == '.')
                continue;
            output(entry->d_name);
            append('\n');
        }
        closedir(dir);
    } else if (!strcmp(command, "cat")) {
        FILE *f = arg && *arg ? fopen(arg, "r") : NULL;
        if (!f) {
            output("Cannot open file.\n");
            return;
        }
        int c, remaining = 1200;
        while (remaining-- && (c = fgetc(f)) != EOF)
            append(c);
        fclose(f);
        append('\n');
    } else if (!strcmp(command, "echo")) {
        output(arg ? arg : "");
        append('\n');
    } else if (!strcmp(command, "clear")) {
        memset(lines, 0, sizeof(lines));
        term_row = term_col = 0;
    } else if (*command) {
        output("Unknown command. Type help.\n");
    }
}

static void key(char c)
{
    if (c == '\r' || c == '\n') {
        output("$ ");
        output(line);
        append('\n');
        if (shell_in >= 0) {
            line[line_len] = '\n';
            if (write(shell_in, line, line_len + 1) < 0)
                output("Shell input closed.\n");
        } else {
            small_shell(line);
        }
        line_len = line_pos = 0;
        line[0] = 0;
    } else if ((c == 127 || c == '\b') && line_pos) {
        memmove(line + line_pos - 1, line + line_pos, line_len - line_pos + 1);
        --line_pos;
        --line_len;
    } else if (c >= 32 && c <= 126 && line_len < TERM_COLS - 2) {
        memmove(line + line_pos + 1, line + line_pos, line_len - line_pos + 1);
        line[line_pos++] = c;
        ++line_len;
    }
    changed = 1;
}

#define GRID_W 30
#define GRID_H 18
#define CELLS (GRID_W * GRID_H)
static uint16_t snake[CELLS];
static int snake_size, food, dx, dy, turn_x, turn_y, lost, paused;
static unsigned rng = 19;
static long long last_move;

static long long millis(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now))
        return 0;
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void place_food(void)
{
    rng = rng * 1664525u + 1013904223u;
    food = (rng >> 12) % CELLS;
    for (int attempts = 0; attempts < CELLS; ++attempts) {
        int occupied = 0;
        for (int i = 0; i < snake_size; ++i)
            occupied |= snake[i] == food;
        if (!occupied)
            return;
        food = (food + 1) % CELLS;
    }
    food = -1;
}

static void start_snake(void)
{
    snake_size = 3;
    snake[0] = GRID_W * 9 + 12;
    snake[1] = snake[0] - 1;
    snake[2] = snake[0] - 2;
    turn_x = dx = 1;
    turn_y = dy = lost = paused = 0;
    last_move = millis();
    place_food();
}

static void tick(void)
{
    long long now = millis();
    if (view != SNAKE || lost || paused || now - last_move < 180)
        return;
    last_move = now;
    dx = turn_x;
    dy = turn_y;
    int x = snake[0] % GRID_W + dx, y = snake[0] / GRID_W + dy;
    changed = 1;
    if (x < 0 || x >= GRID_W || y < 0 || y >= GRID_H) {
        lost = 1;
        return;
    }
    int head = y * GRID_W + x;
    int eat = head == food;
    for (int i = 0; i < snake_size - !eat; ++i) {
        if (snake[i] == head) {
            lost = 1;
            return;
        }
    }
    snake_size += eat;
    memmove(snake + 1, snake, (snake_size - 1) * sizeof(snake[0]));
    snake[0] = head;
    if (eat) {
        place_food();
        lost = food < 0;
    }
}

static void draw(void)
{
    memset(frame, 0, sizeof(frame));
    if (view == SELECTOR) {
        const char *apps[] = {"FILE MANAGER", "TERMINAL", "SNAKE"};
        #ifdef DSLINUX_EMBEDDED_APPS
        header("DSLINUX-LITE", "D-PAD MOVE  A SELECT  B SHELL");
#else
        header("DSLINUX-LITE", "D-PAD MOVE   A SELECT   B CLOSE");
#endif
        for (int i = 0; i < 3; ++i) {
            int y = 42 + i * 37;
            if (i == pick) {
                box(8, y - 6, 240, 21, 1);
                text(14, y, ">", 0);
            }
            text(30, y, apps[i], i != pick);
        }
    } else if (view == FILES) {
        draw_files();
    } else if (view == TERMINAL) {
        header("TERMINAL", "TOUCH KEYS TYPE   B CLOSE   Y CLEAR");
        for (int i = 0; i < TERM_ROWS; ++i)
            text(5, 21 + i * 8, lines[i], 1);
        text(5, 166, "$", 1);
        text(17, 166, line, 1);
        box(17 + line_pos * 6, 174, 5, 1, 1);
    } else {
        char title[32];
        snprintf(title, sizeof(title), "SNAKE    SCORE %d", snake_size - 3);
        header(title, "D-PAD TURN  A RESTART  B CLOSE  X PAUSE");
        box(7, 27, 242, 1, 1);
        box(7, 172, 242, 1, 1);
        box(7, 27, 1, 145, 1);
        box(248, 27, 1, 145, 1);
        for (int i = 0; i < snake_size; ++i)
            box(8 + snake[i] % GRID_W * 8, 28 + snake[i] / GRID_W * 8, 7, 7, 1);
        if (food >= 0)
            box(10 + food % GRID_W * 8, 30 + food / GRID_W * 8, 3, 3, 1);
        if (lost || paused) {
            box(83, 87, 100, 19, 1);
            text(90, 92, paused ? "PAUSED" : "GAME OVER", 0);
        }
    }
}

static void move(int x, int y)
{
    if (view == SNAKE) {
        if ((x && !dx) || (y && !dy)) {
            turn_x = x;
            turn_y = y;
        }
        return;
    }
    if (view == TERMINAL) {
        int position = line_pos + x;
        if (position >= 0 && position <= line_len)
            line_pos = position;
        changed = 1;
        return;
    }
    int delta = y ? y : x;
    if (!delta)
        return;
    if (view == SELECTOR)
        pick = (pick + 3 + delta) % 3;
    else if (view == FILES && viewing) {
        if (delta > 0 || page > 0)
            page += delta;
    } else if (view == FILES && file_count) {
        int next = pick + delta;
        if (next >= 0 && next < file_count)
            pick = next;
        int old_top = file_top;
        if (pick < file_top)
            file_top = pick;
        if (pick >= file_top + FILE_ROWS)
            file_top = pick - FILE_ROWS + 1;
        if (file_top != old_top)
            read_file_page();
    }
    changed = 1;
}

static void button(unsigned code)
{
#ifdef DSLINUX_EMBEDDED_APPS
    if (code == BTN_SOUTH && view == SELECTOR) {
        return_to_shell = stopped = 1;
        return;
    }
#endif
    if (code == BTN_SOUTH && view != SELECTOR) {
        if (view == TERMINAL) {
            close_shell();
            if (!framebuffer_only && framebuffer_fd >= 0) {
                close(framebuffer_fd);
                framebuffer_fd = -1;
                stopped = start_server() != 0;
            }
        }
        pick = view - 1;
        view = SELECTOR;
    } else if (code == BTN_EAST && view == SELECTOR) {
        view = pick + 1;
        if (view == FILES) {
            viewing = 0;
            list_files();
        } else if (view == TERMINAL) {
            open_terminal();
        } else {
            start_snake();
        }
    } else if (view == FILES) {
        if (code == BTN_EAST)
            select_file();
        else if (code == BTN_NORTH)
            browse_parent();
        else if (code == BTN_WEST) {
            viewing = 0;
            list_files();
        }
    } else if (view == SNAKE) {
        if (code == BTN_EAST)
            start_snake();
        else if (code == BTN_NORTH)
            paused = !paused;
    } else if (view == TERMINAL && code == BTN_WEST) {
        memset(lines, 0, sizeof(lines));
        term_row = term_col = 0;
    }
    changed = 1;
}

static void read_pad(void)
{
    struct input_event event;
    while (read(gamepad, &event, sizeof(event)) == sizeof(event)) {
        if (event.type == EV_ABS && event.code == ABS_HAT0X) {
            if (event.value && event.value != hat_x)
                move(event.value, 0);
            hat_x = event.value;
        } else if (event.type == EV_ABS && event.code == ABS_HAT0Y) {
            if (event.value && event.value != hat_y)
                move(0, event.value);
            hat_y = event.value;
        } else if (event.type == EV_KEY && event.value == 1) {
            button(event.code);
        }
    }
}

static int event_loop(void)
{
    gamepad = open("/dev/input/event0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    chdir(HOME_DIR);
    while (!stopped) {
        fd_set readfds;
        FD_ZERO(&readfds);
        if (server_fd >= 0)
            FD_SET(server_fd, &readfds);
        int highest = server_fd;
        if (gamepad >= 0) {
            FD_SET(gamepad, &readfds);
            if (highest < gamepad)
                highest = gamepad;
        }
        if (keyboard >= 0) {
            FD_SET(keyboard, &readfds);
            if (highest < keyboard)
                highest = keyboard;
        }

        if (shell_out >= 0) {
            FD_SET(shell_out, &readfds);
            if (highest < shell_out)
                highest = shell_out;
        }

        tick();
        if (changed) {
            draw();
            if (framebuffer_fd >= 0 ? paint_framebuffer() : paint())
                return -1;
            changed = 0;
        }
        struct timeval delay = { .tv_usec = 50000 };
        if (select(highest + 1, &readfds, NULL, NULL, &delay) <= 0)
            continue;
        if (server_fd >= 0 && FD_ISSET(server_fd, &readfds)) {
            unsigned char message[32];
            if (receive_all(server_fd, message, sizeof(message)) || message[0] == 0)
                return -1;
        }
        if (gamepad >= 0 && FD_ISSET(gamepad, &readfds))
            read_pad();
        if (shell_out >= 0 && FD_ISSET(shell_out, &readfds)) {
            char buffer[96];
            ssize_t n = read(shell_out, buffer, sizeof(buffer));
            for (ssize_t i = 0; i < n; ++i)
                append(buffer[i]);
            if (n == 0) {
                close(shell_out);
                close(shell_in);
                shell_out = shell_in = -1;
                int status;
                if (waitpid(shell_pid, &status, WNOHANG) == shell_pid) {
                    char message[48];
                    if (WIFSIGNALED(status))
                        snprintf(message, sizeof(message), "Shell signal %d.\n", WTERMSIG(status));
                    else
                        snprintf(message, sizeof(message), "Shell status %d.\n", WEXITSTATUS(status));
                    output(message);
                    shell_pid = -1;
                }
                output("Shell closed. Type help for local commands.\n");
            }
            changed = 1;
        }
        if (keyboard >= 0 && FD_ISSET(keyboard, &readfds)) {
            char keys[32];
            ssize_t n = read(keyboard, keys, sizeof(keys));
            for (ssize_t i = 0; i < n; ++i)
                key(keys[i]);
        }
    }
    return return_to_shell ? 0 : -1;
}

int main(int argc, char **argv)
{
    if (argc != (framebuffer_only ? 1 : 2))
        return 2;

    if (getenv("DSLINUX_GUI_TERMINAL")) {
        fputs("Close Terminal with B to return to the app selector.\n", stderr);
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    int status;
    if (framebuffer_only) {
        black = 0;
        white = 0x7fff;
        framebuffer_fd = open_framebuffer();
        if (framebuffer_fd < 0)
            perror("TinyX apps: open framebuffer");
        status = framebuffer_fd < 0 || event_loop();
    } else {
        server_path = argv[1];
        status = start_server() || event_loop();
    }
    close_shell();
    if (framebuffer_fd >= 0)
        close(framebuffer_fd);
    if (gamepad >= 0)
        close(gamepad);
    stop_server();
    if (status)
        fprintf(stderr, "TinyX apps: display stopped. Reboot to restart.\n");
    while (getpid() == 1)
        pause();
    return status;
}
