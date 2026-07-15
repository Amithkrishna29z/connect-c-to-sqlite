#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sqlite3.h"

static void read_line(char *buf, int size) {
    if (fgets(buf, size, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
}

static void add_person(sqlite3 *db) {
    char name[100];
    char age_text[32];

    printf("  name: ");
    read_line(name, sizeof name);

    printf("  age:  ");
    read_line(age_text, sizeof age_text);
    int age = atoi(age_text);

    sqlite3_stmt *ins;
    sqlite3_prepare_v2(db, "INSERT INTO people (name, age) VALUES (?1, ?2);",
                       -1, &ins, NULL);
    sqlite3_bind_text(ins, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(ins, 2, age);

    if (sqlite3_step(ins) == SQLITE_DONE)
        printf("  saved %s (%d)\n", name, age);
    else
        printf("  save failed: %s\n", sqlite3_errmsg(db));

    sqlite3_finalize(ins);
}

static void list_people(sqlite3 *db) {
    sqlite3_stmt *sel;
    sqlite3_prepare_v2(db, "SELECT name, age FROM people ORDER BY name;",
                       -1, &sel, NULL);

    int count = 0;
    while (sqlite3_step(sel) == SQLITE_ROW) {
        const unsigned char *name = sqlite3_column_text(sel, 0);
        int age = sqlite3_column_int(sel, 1);
        printf("  - %s, %d\n", name, age);
        count++;
    }
    if (count == 0) printf("  (nobody in the database yet)\n");

    sqlite3_finalize(sel);
}

int main(void) {
    sqlite3 *db;

    if (sqlite3_open("toy.db", &db) != SQLITE_OK) {
        fprintf(stderr, "open failed: %s\n", sqlite3_errmsg(db));
        return 1;
    }

    sqlite3_exec(db,
        "CREATE TABLE IF NOT EXISTS people (name TEXT, age INTEGER);",
        NULL, NULL, NULL);

    char choice[16];
    for (;;) {
        printf("\n=== people database ===\n");
        printf("1) add a person\n");
        printf("2) list everyone\n");
        printf("3) quit\n");
        printf("choose: ");

        read_line(choice, sizeof choice);

        if (strcmp(choice, "1") == 0) {
            add_person(db);
        } else if (strcmp(choice, "2") == 0) {
            list_people(db);
        } else if (strcmp(choice, "3") == 0) {
            break;
        } else {
            printf("  please type 1, 2, or 3\n");
        }
    }

    sqlite3_close(db);
    printf("bye\n");
    return 0;
}
