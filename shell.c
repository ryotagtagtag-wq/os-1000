#include "user.h"
#include "common.h"

#define HIST_MAX    16
#define HIST_LEN    128
#define ALIAS_MAX   8
#define ALIAS_NAME_LEN 16
#define ALIAS_VAL_LEN  64
#define LINE_MAX    256
#define MAX_ARGS    16
#define ENV_MAX     16
#define ENV_NAME_LEN 32
#define ENV_VAL_LEN  128

static char history[HIST_MAX][HIST_LEN];
static int hist_count = 0;

static bool alias_in_use[ALIAS_MAX];
static char alias_name[ALIAS_MAX][ALIAS_NAME_LEN];
static char alias_val[ALIAS_MAX][ALIAS_VAL_LEN];

static char prompt_buf[64];

typedef struct {
    bool in_use;
    char name[ENV_NAME_LEN];
    char value[ENV_VAL_LEN];
} env_var_t;

static env_var_t env_table[ENV_MAX];

static char line_buf[LINE_MAX];

static void update_prompt(void) {
    for (int i = 0; i < ENV_MAX; i++) {
        if (env_table[i].in_use && !strcmp(env_table[i].name, "PS1")) {
            strcpy(prompt_buf, env_table[i].value);
            return;
        }
    }
    strcpy(prompt_buf, "osh> ");
}

static const char * __attribute__((used)) env_get(const char *name) {
    for (int i = 0; i < ENV_MAX; i++)
        if (env_table[i].in_use && !strcmp(env_table[i].name, name))
            return env_table[i].value;
    return NULL;
}

static int env_set(const char *name, const char *value) {
    for (int i = 0; i < ENV_MAX; i++) {
        if (!env_table[i].in_use) {
            env_table[i].in_use = true;
            strcpy(env_table[i].name, name);
            strcpy(env_table[i].value, value);
            return 0;
        }
        if (env_table[i].in_use && !strcmp(env_table[i].name, name)) {
            strcpy(env_table[i].value, value);
            return 0;
        }
    }
    return -1;
}

static int env_unset(const char *name) {
    for (int i = 0; i < ENV_MAX; i++) {
        if (env_table[i].in_use && !strcmp(env_table[i].name, name)) {
            env_table[i].in_use = false;
            return 0;
        }
    }
    return -1;
}

static void hist_add(const char *line) {
    if (hist_count < HIST_MAX) {
        strcpy(history[hist_count++], line);
    } else {
        for (int i = 1; i < HIST_MAX; i++)
            strcpy(history[i - 1], history[i]);
        strcpy(history[HIST_MAX - 1], line);
    }
}

static void hist_show(void) {
    for (int i = 0; i < hist_count; i++)
        printf("  %d  %s\n", i, history[i]);
}

static int alias_find(const char *name) {
    for (int i = 0; i < ALIAS_MAX; i++)
        if (alias_in_use[i] && !strcmp(alias_name[i], name))
            return i;
    return -1;
}

static int alias_add(const char *name, const char *val) {
    int idx = alias_find(name);
    if (idx >= 0) {
        strcpy(alias_val[idx], val);
        return idx;
    }
    for (int i = 0; i < ALIAS_MAX; i++) {
        if (!alias_in_use[i]) {
            alias_in_use[i] = true;
            strcpy(alias_name[i], name);
            strcpy(alias_val[i], val);
            return i;
        }
    }
    return -1;
}

static void alias_show(void) {
    for (int i = 0; i < ALIAS_MAX; i++)
        if (alias_in_use[i])
            printf("alias %s='%s'\n", alias_name[i], alias_val[i]);
}

static void alias_remove(const char *name) {
    int idx = alias_find(name);
    if (idx >= 0)
        alias_in_use[idx] = false;
}

static int tokenize(char *line, char **argv, int max_args) {
    int argc = 0;
    char *p = line;

    while (*p) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '\0')
            break;
        if (argc >= max_args)
            break;
        if (*p == '"') {
            p++;
            argv[argc++] = p;
            while (*p && *p != '"')
                p++;
            if (*p == '"')
                *p++ = '\0';
        } else {
            argv[argc++] = p;
            while (*p && *p != ' ' && *p != '\t')
                p++;
            if (*p)
                *p++ = '\0';
        }
    }
    return argc;
}

static void apply_alias(char **argv, int *argc) {
    if (*argc == 0)
        return;
    int idx = alias_find(argv[0]);
    if (idx < 0)
        return;

    char *replacement = alias_val[idx];
    char tmp[LINE_MAX];
    int tlen = 0;
    for (int i = 0; replacement[i] && tlen < LINE_MAX - 1; i++)
        tmp[tlen++] = replacement[i];
    for (int i = 1; i < *argc && tlen < LINE_MAX - 1; i++) {
        tmp[tlen++] = ' ';
        for (int j = 0; argv[i][j] && tlen < LINE_MAX - 1; j++)
            tmp[tlen++] = argv[i][j];
    }
    tmp[tlen] = '\0';

    strcpy(line_buf, tmp);
    *argc = tokenize(line_buf, argv, MAX_ARGS);
}

#define PKG_MAX       8
#define PKG_NAME_LEN  32
#define PKG_DESC_LEN  64

typedef struct {
    bool installed;
    char name[PKG_NAME_LEN];
    char desc[PKG_DESC_LEN];
} package_t;

static package_t pkg_db[PKG_MAX];
static int pkg_count = 0;

static const char *builtin_pkgs[][2] = {
    {"vim", "Text editor"},
    {"gcc", "C compiler"},
    {"make", "Build automation tool"},
    {"git", "Version control system"},
    {"curl", "URL transfer tool"},
    {"python", "Programming language"},
    {"zsh", "Z shell"},
    {"apt", "Package manager"},
};

static void pkg_init(void) {
    pkg_count = 0;
    for (int i = 0; i < (int)(sizeof(builtin_pkgs) / sizeof(builtin_pkgs[0])); i++) {
        if (pkg_count >= PKG_MAX)
            break;
        package_t *p = &pkg_db[pkg_count++];
        p->installed = false;
        strcpy(p->name, builtin_pkgs[i][0]);
        strcpy(p->desc, builtin_pkgs[i][1]);
    }
}

static package_t *pkg_lookup(const char *name) {
    for (int i = 0; i < pkg_count; i++)
        if (!strcmp(pkg_db[i].name, name))
            return &pkg_db[i];
    return NULL;
}

static int pkg_install(const char *name) {
    package_t *p = pkg_lookup(name);
    if (!p)
        return -1;
    p->installed = true;
    return 0;
}

static int pkg_remove(const char *name) {
    package_t *p = pkg_lookup(name);
    if (!p)
        return -1;
    p->installed = false;
    return 0;
}

static void cmd_help(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("Builtin commands:\n");
    printf("  help      Show this help\n");
    printf("  exit      Exit the shell\n");
    printf("  echo      Echo arguments\n");
    printf("  pwd       Print working directory\n");
    printf("  cd        Change directory\n");
    printf("  ls        List files\n");
    printf("  cat       Display file contents\n");
    printf("  set       Set environment variable\n");
    printf("  env       Show environment variables\n");
    printf("  unset     Unset environment variable\n");
    printf("  apt       Package manager\n");
    printf("  alias     Show/set aliases\n");
    printf("  unalias   Remove alias\n");
    printf("  history   Show command history\n");
}

static void cmd_exit(int argc, char **argv) {
    (void) argc; (void) argv;
    exit();
}

static void cmd_echo(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (i > 1)
            putchar(' ');
        printf("%s", argv[i]);
    }
    putchar('\n');
}

static void cmd_pwd(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("/\n");
}

static void cmd_cd(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("cd: no directories supported\n");
}

static void cmd_ls(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("Files on disk:\n");
    /* tar ファイルシステムからファイル一覧を読む */
    char buf[2048];
    int len = readfile("disk.tar", buf, sizeof(buf));
    if (len > 0)
        printf("  disk.tar (%d bytes)\n", len);
    printf("  hello.txt (sample)\n");
}

static void cmd_cat(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: cat <file>\n");
        return;
    }
    char buf[2048];
    int len = readfile(argv[1], buf, sizeof(buf) - 1);
    if (len < 0) {
        printf("cat: no such file: %s\n", argv[1]);
        return;
    }
    buf[len] = '\0';
    printf("%s", buf);
    if (len > 0 && buf[len - 1] != '\n')
        putchar('\n');
}

static void cmd_set(int argc, char **argv) {
    if (argc < 3) {
        printf("Usage: set <name> <value>\n");
        return;
    }
    if (env_set(argv[1], argv[2]) != 0)
        printf("set: environment full\n");
    if (!strcmp(argv[1], "PS1"))
        update_prompt();
}

static void cmd_env(int argc, char **argv) {
    (void) argc; (void) argv;
    for (int i = 0; i < ENV_MAX; i++)
        if (env_table[i].in_use)
            printf("%s=%s\n", env_table[i].name, env_table[i].value);
}

static void cmd_unset(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: unset <name>\n");
        return;
    }
    env_unset(argv[1]);
}

static void cmd_apt(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: apt <install|remove|list|search> <package>\n");
        return;
    }
    if (strcmp(argv[1], "list") == 0) {
        printf("Installed packages:\n");
        for (int i = 0; i < pkg_count; i++)
            if (pkg_db[i].installed)
                printf("  %s - %s\n", pkg_db[i].name, pkg_db[i].desc);
    } else if (strcmp(argv[1], "search") == 0) {
        if (argc < 3) {
            printf("Usage: apt search <package>\n");
            return;
        }
        package_t *p = pkg_lookup(argv[2]);
        if (p)
            printf("%s - %s%s\n", p->name, p->desc, p->installed ? " [installed]" : "");
        else
            printf("Package not found: %s\n", argv[2]);
    } else if (strcmp(argv[1], "install") == 0) {
        if (argc < 3) {
            printf("Usage: apt install <package>\n");
            return;
        }
        if (pkg_install(argv[2]) == 0)
            printf("Installed %s\n", argv[2]);
        else
            printf("Package not found: %s\n", argv[2]);
    } else if (strcmp(argv[1], "remove") == 0) {
        if (argc < 3) {
            printf("Usage: apt remove <package>\n");
            return;
        }
        if (pkg_remove(argv[2]) == 0)
            printf("Removed %s\n", argv[2]);
        else
            printf("Package not found: %s\n", argv[2]);
    } else {
        printf("Unknown apt subcommand: %s\n", argv[1]);
    }
}

static void execute(char *line) {
    if (strlen(line) == 0)
        return;

    hist_add(line);

    strcpy(line_buf, line);
    char *argv[MAX_ARGS];
    int argc = tokenize(line_buf, argv, MAX_ARGS);
    if (argc == 0)
        return;

    apply_alias(argv, &argc);
    if (argc == 0)
        return;

    if (!strcmp(argv[0], "help") || !strcmp(argv[0], "?"))
        cmd_help(argc, argv);
    else if (!strcmp(argv[0], "exit") || !strcmp(argv[0], "quit"))
        cmd_exit(argc, argv);
    else if (!strcmp(argv[0], "echo"))
        cmd_echo(argc, argv);
    else if (!strcmp(argv[0], "pwd"))
        cmd_pwd(argc, argv);
    else if (!strcmp(argv[0], "cd"))
        cmd_cd(argc, argv);
    else if (!strcmp(argv[0], "ls"))
        cmd_ls(argc, argv);
    else if (!strcmp(argv[0], "cat"))
        cmd_cat(argc, argv);
    else if (!strcmp(argv[0], "set"))
        cmd_set(argc, argv);
    else if (!strcmp(argv[0], "env"))
        cmd_env(argc, argv);
    else if (!strcmp(argv[0], "unset"))
        cmd_unset(argc, argv);
    else if (!strcmp(argv[0], "apt"))
        cmd_apt(argc, argv);
    else if (!strcmp(argv[0], "alias")) {
        if (argc < 2)
            alias_show();
        else if (argc == 2) {
            int idx = alias_find(argv[1]);
            if (idx >= 0)
                printf("alias %s='%s'\n", alias_name[idx], alias_val[idx]);
            else
                printf("osh: alias not found: %s\n", argv[1]);
        } else
            alias_add(argv[1], argv[2]);
    } else if (!strcmp(argv[0], "unalias")) {
        if (argc < 2)
            printf("Usage: unalias <name>\n");
        else
            alias_remove(argv[1]);
    } else if (!strcmp(argv[0], "history"))
        hist_show();
    else
        printf("osh: command not found: %s\n", argv[0]);
}

void main(void) {
    pkg_init();
    env_set("PS1", "osh> ");
    env_set("PATH", "/bin");
    env_set("USER", "root");
    update_prompt();

    printf("osh - zsh-like shell\n");
    printf("Type 'help' for builtin commands, 'exit' to quit.\n\n");

    while (1) {
        printf("%s", prompt_buf);

        int i = 0;
        while (1) {
            char ch = getchar();
            if (ch < 0)
                continue;
            if (ch == '\r' || ch == '\n') {
                putchar('\n');
                line_buf[i] = '\0';
                break;
            } else if (ch == '\b' || ch == 127) {
                if (i > 0) {
                    i--;
                    putchar('\b');
                    putchar(' ');
                    putchar('\b');
                }
            } else if (ch >= 32 && i < LINE_MAX - 1) {
                line_buf[i++] = ch;
                putchar(ch);
            }
        }

        execute(line_buf);
    }
}
