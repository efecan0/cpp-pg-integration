# PostgreSQL Integration with libpq (C++)

This document describes the PostgreSQL integration layer built using **libpq (C API)** and wrapped in modern C++ with RAII principles.

The goal of this layer is:

- Safe memory management
- Centralized SQL execution
- Exception-based error handling
- Transaction safety
- Clean integration testing

---

# 1. Why libpq?

libpq is the official PostgreSQL C client library.

It provides:
- Connection handling
- SQL execution
- Result parsing
- Error reporting

However, it is a **C library**, meaning:
- Manual memory management
- Status-code-based error handling
- Raw pointers (`PGconn*`, `PGresult*`)

To make it safe and idiomatic in C++, we wrap it using RAII.

---

# 2. Architecture Overview

```
src/db/
 ├── pg.hpp
 ├── pg.cpp
```

Core components:

- `PgConn` → connection management
- `Result` → RAII wrapper for PGresult
- `Tx` → transaction guard

---

# 3. Core Design Principles

## 3.1 RAII

Resources are acquired in constructors and released in destructors.

- `PGconn*` → released by `PQfinish`
- `PGresult*` → released by `PQclear`

This guarantees:
- No leaks
- Exception safety
- Deterministic cleanup

---

## 3.2 Single SQL Gateway

All database communication goes through `PgConn`.

This prevents:
- Scattered SQL execution
- Inconsistent error handling
- Hard-to-debug connection issues

---

## 3.3 Parameterized Queries Only

We always prefer:

```
SELECT * FROM users WHERE id = $1
```

instead of:

```
"SELECT * FROM users WHERE id=" + id
```

Reasons:
- SQL injection prevention
- Proper escaping
- Safe NULL handling
- Better server-side query planning

---

# 4. PgConn Responsibilities

`PgConn` handles:

- Connecting (`PQconnectdb`)
- Disconnecting (`PQfinish`)
- Executing SQL
- Executing parameterized SQL
- Error extraction (`PQerrorMessage`)
- Transaction management

Connection example:

```
host=127.0.0.1 port=5432 dbname=mydb user=myuser password=mypass
```

---

# 5. Result Wrapper

`Result` owns `PGresult*`.

Responsibilities:

- Automatically calls `PQclear`
- Provides:
  - rows()
  - cols()
  - value(row, col)
- Handles NULL via `std::optional`

Result status types:

- `PGRES_COMMAND_OK` → INSERT/UPDATE/DELETE
- `PGRES_TUPLES_OK` → SELECT
- Other → treated as error

---

# 6. Transaction Guard (Tx)

`Tx` class:

- Calls `BEGIN` on construction
- Calls `ROLLBACK` in destructor (if not committed)
- Calls `COMMIT` when `commit()` is explicitly invoked

This ensures:

- No half-completed transactions
- Clean rollback during tests
- Safe exception handling

---

# 7. Error Handling

All failures throw `PgError`.

Sources of errors:

- Connection failure
- Query failure
- Unexpected result status

Error messages come from:

```
PQerrorMessage(conn)
```

This ensures PostgreSQL-native error reporting.

---

# 8. Thread Safety

Important rules:

- Do NOT share a single `PGconn*` across threads concurrently.
- Use:
  - One connection per thread
  OR
  - A connection pool

libpq is thread-safe globally but not safe for concurrent use of the same connection object.

---

# 9. Integration Testing Strategy

We use Docker PostgreSQL for integration testing.

Each test:

1. Opens a connection
2. Starts a transaction
3. Executes SQL
4. Validates results
5. Automatically rolls back

This guarantees:

- Clean database state
- No test interference
- Deterministic behavior

---

# 10. Running Test Database

Docker:

```
docker compose up -d
```

Default connection:

```
host=127.0.0.1 port=5432 dbname=mydb user=myuser password=mypass
```

---

# 11. Example Usage

```
PgConn db(connStr);

Tx tx(db);

db.execParams(
  "INSERT INTO users(name, age) VALUES($1, $2)",
  { "Brocan", "24" }
);

auto res = db.execParams(
  "SELECT name FROM users WHERE name=$1",
  { "Brocan" }
);

tx.commit();
```

---

# 12. Future Improvements

Planned enhancements:

- Prepared statement caching
- Connection pooling
- Retry strategy
- Query timeout handling
- Structured logging
- Metrics collection

---

# 13. Common Pitfalls

Avoid:

- Forgetting `PQclear`
- String concatenation SQL
- Ignoring result status
- Sharing connection across threads
- Leaving transactions open

---

# 14. Why Not libpqxx?

We intentionally use libpq directly because:

- Full control over execution
- Minimal abstraction
- Better understanding of PostgreSQL internals
- Easier custom extension

libpqxx can be used for faster development, but this layer prioritizes control and clarity.

---

# End of Document