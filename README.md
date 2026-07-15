# connect-c-to-sqlite

A tiny, beginner-friendly console app in **C** that stores data in a **SQLite** database. You type a person's name and age at a menu, it saves them into a real database file (`toy.db`), and can list everyone back. The whole thing is one short C file — the goal is to *understand how C talks to a database*, not to build something fancy.

```
=== people database ===
1) add a person
2) list everyone
3) quit
choose: 1
  name: Ada
  age:  36
  saved Ada (36)
```

---

## The concept

**SQLite has no server.** Unlike MySQL or Postgres (where a database process runs in the background and you connect to it over a network), SQLite *is just a file* on your disk, and the "database engine" is a **library** your program links against. So "connecting to the database" really means *opening a file* from inside your program.

That's why this project includes `sqlite3.c` — that single file **is** the entire SQLite engine. We compile it directly into our program, so:

- there's nothing to install, no server to start, no DLL to ship;
- `main.exe` is completely self-contained;
- opening the database is as cheap as opening a file.

The data lives in `toy.db`, which SQLite creates automatically the first time you run the program.

## The five API calls that are the whole idea

Almost every SQLite C program is built from the same handful of functions. If you've used JDBC in Java, the mapping is nearly one-to-one:

| What you want to do | SQLite C function | Java/JDBC equivalent |
|---|---|---|
| Connect (open the DB file) | `sqlite3_open` | `DriverManager.getConnection()` |
| Run a plain SQL statement | `sqlite3_exec` | `Statement.execute()` |
| Prepare a query with values | `sqlite3_prepare_v2` | `conn.prepareStatement()` |
| Fill in a placeholder value | `sqlite3_bind_text` / `sqlite3_bind_int` | `ps.setString()` / `ps.setInt()` |
| Run it / step through results | `sqlite3_step` | `ps.executeUpdate()` / `rs.next()` |
| Read a column from a result row | `sqlite3_column_text` / `sqlite3_column_int` | `rs.getString()` / `rs.getInt()` |
| Free a finished statement | `sqlite3_finalize` | `ps.close()` |
| Close the connection | `sqlite3_close` | `conn.close()` |

**Two gotchas worth memorizing:**

1. **Binds are 1-indexed, columns are 0-indexed.** When you fill in a placeholder you count from **1** (`sqlite3_bind_int(ins, 1, ...)`); when you read a result column you count from **0** (`sqlite3_column_int(sel, 0)`). Mixing these up is the classic beginner bug.
2. **There's no garbage collector.** Every prepared statement you create must be freed with `sqlite3_finalize`, and the connection closed with `sqlite3_close`. In C, cleanup is your job.

## Why placeholders (`?1`, `?2`) instead of building the SQL string?

Look at the insert:

```c
sqlite3_prepare_v2(db, "INSERT INTO people (name, age) VALUES (?1, ?2);", -1, &ins, NULL);
sqlite3_bind_text(ins, 1, name, -1, SQLITE_TRANSIENT);
sqlite3_bind_int(ins, 2, age);
```

The `?1` and `?2` are **placeholders**. We don't paste the user's typed name into the SQL text — we hand it to SQLite *separately* via `sqlite3_bind_*`. This is a **prepared statement**, and it matters for two reasons: it's safe from SQL injection (a name like `Robert'); DROP TABLE people;--` is treated as plain text, not code), and SQLite can reuse the compiled query.

---

## Walking through `main.c`

The program is four small pieces.

### 1. Read a line of console input

```c
static void read_line(char *buf, int size) {
    if (fgets(buf, size, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
}
```

`fgets` reads what you type, but it *keeps* the newline you pressed Enter for. The `strcspn(buf, "\r\n")` line finds that trailing newline (or Windows `\r\n`) and chops it off, so `"Ada\n"` becomes `"Ada"`.

### 2. Add a person (prepare → bind → step → finalize)

```c
static void add_person(sqlite3 *db) {
    char name[100], age_text[32];

    printf("  name: ");  read_line(name, sizeof name);
    printf("  age:  ");  read_line(age_text, sizeof age_text);
    int age = atoi(age_text);            // "36" (text) -> 36 (number)

    sqlite3_stmt *ins;
    sqlite3_prepare_v2(db, "INSERT INTO people (name, age) VALUES (?1, ?2);", -1, &ins, NULL);
    sqlite3_bind_text(ins, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(ins, 2, age);

    sqlite3_step(ins);       // actually runs the INSERT
    sqlite3_finalize(ins);   // always free the statement
}
```

This is the **most important pattern in the whole project** — you'll use `prepare → bind → step → finalize` for basically every write. Note `SQLITE_TRANSIENT`: it tells SQLite to make its *own copy* of the `name` string, so it's safe even though our `name` buffer is a local variable that disappears when the function returns.

### 3. List everyone (the result-set loop)

```c
static void list_people(sqlite3 *db) {
    sqlite3_stmt *sel;
    sqlite3_prepare_v2(db, "SELECT name, age FROM people ORDER BY name;", -1, &sel, NULL);

    while (sqlite3_step(sel) == SQLITE_ROW) {          // one loop iteration = one row
        const unsigned char *name = sqlite3_column_text(sel, 0);   // column 0
        int age = sqlite3_column_int(sel, 1);                      // column 1
        printf("  - %s, %d\n", name, age);
    }
    sqlite3_finalize(sel);
}
```

Here `sqlite3_step` returns `SQLITE_ROW` once per matching row — so the `while` loop *is* the result set (like `while (rs.next())` in Java). Columns are read by index, starting at **0**.

### 4. The menu loop in `main`

```c
sqlite3_open("toy.db", &db);                    // open (creates the file if needed)
sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS people (name TEXT, age INTEGER);", NULL, NULL, NULL);

for (;;) {
    // print menu, read choice
    if      (choice == "1") add_person(db);
    else if (choice == "2") list_people(db);
    else if (choice == "3") break;
}
sqlite3_close(db);                              // close
```

`sqlite3_exec` is the shortcut for running a fixed SQL string that has no user values in it — perfect for the one-time `CREATE TABLE`. The `IF NOT EXISTS` means it's safe to run every launch. Then the loop just dispatches your menu choice to the right function, and we `sqlite3_close` on the way out.

---

## Project files

| File | What it is |
|---|---|
| `main.c` | Your program — the code above. **This is the only file to read to understand the project.** |
| `sqlite3.c` | The entire SQLite engine as one file ("the amalgamation"). Compiled into your program. Not yours to edit. |
| `sqlite3.h` | SQLite's function declarations, so the compiler knows about `sqlite3_open` etc. |
| `build.bat` | Compiles `main.c` + `sqlite3.c` into `main.exe`. |
| `toy.db` | *(created at runtime)* the actual database file holding your data. |

---

## Build & run (Windows)

You need a C compiler. This project was built with **gcc** from [MSYS2](https://www.msys2.org/).

**Build:**

```
build.bat
```

You should see `built main.exe`.

**Run:**

```
main.exe
```

> **Note on `build.bat`:** it compiles into your `%TEMP%` folder and then moves `main.exe` back here. That extra step exists because this project lived in a **OneDrive** folder, and OneDrive + Windows Defender briefly lock a newly-created `.exe` while the linker is still writing it, which makes a plain `gcc ... -o main.exe` fail with `Permission denied`. If your copy isn't inside OneDrive, you can compile in one line instead:
>
> ```
> gcc -O2 main.c sqlite3.c -o main.exe
> ```

**Peek at the database directly** (optional, if you have the `sqlite3` command-line tool):

```
sqlite3 toy.db "SELECT * FROM people;"
```

This proves your data really is stored in the database file, not just printed by the program.

---

## Ideas to extend it

Each is a small, self-contained exercise using the same patterns:

1. **Delete a person** — add menu option `4` using `DELETE FROM people WHERE name = ?1;`.
2. **Search by name** — `SELECT ... WHERE name LIKE ?1;` with a `%pattern%` bind.
3. **Add more fields** — e.g. an `email TEXT` column; update the `CREATE TABLE`, the insert, and the list.
4. **Prevent duplicates** — make `name` a `PRIMARY KEY` and use `INSERT OR REPLACE`.
