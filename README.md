# lite-hash-db

轻量级通用哈希数据库库（C99），基于开放寻址哈希表，支持多类型共存。

## 架构

```
lite-hash-db/
├── Makefile                # 构建脚本
├── src/                    # 源代码
│   ├── hash_db.h           # 通用哈希 DB API + 类型生成宏
│   ├── hash_db.c           # API 实现
│   ├── jhash.h             # Jenkins 哈希函数
│   └── khash.h             # 开放寻址哈希表（基于 klib）
└── lib/                    # 编译产物（make 后生成）
    └── libhashdb.so
```

## 构建

```bash
make          # Debug 构建（含调试符号 -g，-O2 优化）
make release  # Release 构建（-O3 -flto -s，高性能、小体积）
make clean    # 清理编译产物
```

**依赖**: GCC（C99）

## 快速开始

```c
// 1. 定义数据类型
typedef struct { uint32_t id; }                person_key_t;
typedef struct { person_key_t key; char name[32]; int age; } person_t;

// 2. 自动生成标准回调（hash/cmp/init）
HASH_DB_STD_CALLBACKS(person, person_t, person_key_t)

// 3. 定义 dump 函数
static void person_dump(const void *e, FILE *fp) {
    const person_t *p = (const person_t *)e;
    fprintf(fp, "id=%u name=%s age=%d\n", p->key.id, p->name, p->age);
}

// 4. 生成类型化 API
HASH_DB_DEFINE_EX(person, person_t, person_key_t,
                  person_hash, person_cmp, person_init,
                  person_dump, NULL)

// 5. 使用
hash_db_t db;
person_db_init(&db);

person_key_t key = {42};
bool is_new;
person_t *p = person_db_put(&db, &key, &is_new);
strcpy(p->name, "Alice");
p->age = 30;

p = person_db_get(&db, &key);

HASH_DB_FOREACH((&db), person_t, p) {
    printf("id=%u name=%s\n", p->key.id, p->name);
}

person_db_destroy(&db);
```

## API

每个类型通过 `HASH_DB_DEFINE` / `HASH_DB_DEFINE_EX` 宏生成以下函数：

| 函数 | 说明 |
|------|------|
| `xxx_db_init(db)` | 初始化数据库 |
| `xxx_db_destroy(db)` | 销毁数据库 |
| `xxx_db_put(db, key, &is_new)` | 插入或获取已有条目 |
| `xxx_db_get(db, key)` | 按 key 查找 |
| `xxx_db_del(db, key)` | 按 key 删除 |
| `xxx_db_foreach(db, callback, arg)` | 遍历所有条目 |
| `xxx_db_count(db)` | 返回条目数 |

## 许可

MIT
