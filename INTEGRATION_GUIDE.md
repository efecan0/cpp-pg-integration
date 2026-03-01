# libpq_cpp Integration Guide

This guide explains how to integrate the `libpq_cpp` module into an existing C++ project.

The module provides:
- `db::PgConn` for connection and SQL execution
- `db::Result` for safe `PGresult*` ownership (RAII)
- `db::Tx` for transaction safety (`BEGIN` / `COMMIT` / automatic `ROLLBACK`)
- `db::PgError` for exception-based error handling

---

## 1) What You Are Integrating

Core API:
- Header: `src/db/pg.hpp`
- Implementation: `src/db/pg.cpp`

Design goals:
- Minimal wrapper over `libpq`
- Safe resource cleanup through RAII
- Parameterized queries as default usage
- Explicit transaction control with safe fallback rollback

---

## 2) Integration Strategies

You have two common choices.

### A. Add as Source Subdirectory (Recommended)

Use this when your main project is CMake-based and you want the fastest integration.

1. Add this repository under your project, for example:
   - `external/libpq_cpp`
2. In your root `CMakeLists.txt`:

```cmake
add_subdirectory(external/libpq_cpp)
target_link_libraries(your_app PRIVATE libpq_cpp::libpq_cpp)
```

3. Use in source files:

```cpp
#include "db/pg.hpp"
```

Benefits:
- Simple and direct
- No separate package installation step
- Easy local development/debugging

---

### B. Install and Consume as CMake Package

Use this when your organization prefers reusable installed packages.

1. Build and install this module:

```bash
cmake -S . -B build
cmake --build build --config Release
cmake --install build --prefix install
```

2. In your consumer project:

```cmake
list(APPEND CMAKE_PREFIX_PATH "/path/to/libpq_cpp/install")
find_package(libpq_cpp REQUIRED CONFIG)
target_link_libraries(your_app PRIVATE libpq_cpp::libpq_cpp)
```

> Note: If `find_package(libpq_cpp CONFIG)` cannot locate package config files in your environment, use Strategy A (`add_subdirectory`) first for immediate integration.

---

## 3) Consumer Project Requirements

Your project needs:
- C++17 enabled
- `libpq` development package available at build time
- PostgreSQL server reachable at runtime

Typical dependencies by platform:
- Ubuntu/Debian: `libpq-dev`
- Fedora: `postgresql-devel`
- Windows: `libpq` via vcpkg or PostgreSQL installer dev files

---

## 4) Runtime Configuration

Use one connection string source for consistency.

Recommended environment variable:
- `PG_CONNINFO`

Example value:

```text
host=127.0.0.1 port=5432 dbname=mydb user=myuser password=mypass
```

In your application:

```cpp
const char* env = std::getenv("PG_CONNINFO");
std::string connInfo = env ? env : "host=127.0.0.1 port=5432 dbname=mydb user=myuser password=mypass";
db::PgConn dbConn(connInfo);
```

Best practices:
- Keep credentials outside source code
- Inject values using environment, secret manager, or deployment config

---

## 5) Recommended Usage Pattern

### 5.1 Open Connection Once Per Service Component

```cpp
db::PgConn db(connInfo);
```

### 5.2 Wrap Write Flows in Transaction Guard

```cpp
db::Tx tx(db);
db.execParams("INSERT INTO users(name, age) VALUES($1, $2)", std::vector<std::string>{"Alice", "31"});
tx.commit();
```

If `commit()` is not called, destructor triggers `ROLLBACK`.

### 5.3 Use Parameterized Queries Only

Good:

```cpp
auto res = db.execParams("SELECT name FROM users WHERE id = $1", std::vector<std::string>{userId});
```

Avoid:

```cpp
// Do not concatenate SQL with user input.
auto sql = "SELECT name FROM users WHERE id=" + userId;
```

### 5.4 Handle NULL Safely

```cpp
auto nameOpt = res.valueOpt(0, 0);
if (nameOpt) {
  // use *nameOpt
}
```

Use `value()` only when the cell is guaranteed non-null.

---

## 6) Error Handling Contract

All module-level failures throw exceptions:
- `db::PgError` (derives from `std::runtime_error`)

You should catch at your service boundary:

```cpp
try {
  // db operations
} catch (const db::PgError& ex) {
  // map to domain or HTTP error
}
```

Recommendation:
- Convert `PgError` to your application's unified error model
- Keep SQL and low-level details in logs, not end-user messages

---

## 7) Threading and Concurrency Rules

`libpq` rule of thumb:
- Do not use one `PGconn*` concurrently from multiple threads

For this wrapper:
- Do not share one `db::PgConn` across active threads at the same time
- Use one connection per worker/thread, or a connection pool at a higher layer

---

## 8) Integration Testing Setup

The repository includes Docker-based test workflow:
- PostgreSQL service via `docker-compose.yml`
- Full pipeline via `docker-compose.full.yml` (build + test + run)

### Quick start

```bash
docker compose -f docker-compose.full.yml up --abort-on-container-exit cpp_runner
```

This performs:
1. CMake configure
2. Build targets
3. Run `ctest`
4. Run example binary

---

## 9) CI Pipeline Example

A typical CI sequence:

1. Start PostgreSQL container
2. Set `PG_CONNINFO`
3. Configure and build
4. Execute tests with `ctest`

Example shell steps:

```bash
docker compose up -d
export PG_CONNINFO="host=127.0.0.1 port=5432 dbname=mydb user=myuser password=mypass"
cmake -S . -B build -DLIBPQ_CPP_BUILD_TESTS=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
```

---

## 10) Production Readiness Checklist

Before using in production, validate:

- [ ] Credentials managed securely (no hardcoded secrets)
- [ ] Connection retry/backoff strategy defined at application layer
- [ ] Query timeout and cancellation policy defined
- [ ] Logging includes SQL error context (without leaking secrets)
- [ ] Migrations/schema managed separately (Flyway/Liquibase/custom)
- [ ] Connection lifecycle policy documented (startup/shutdown/reconnect)
- [ ] Load tests cover concurrent DB usage

---

## 11) Extension Points (If Needed)

You can extend this module with:
- Prepared statement caching
- Connection pooling wrapper
- Query timeout helpers
- Structured metrics and tracing hooks

Suggested layering:
- Keep `db::PgConn` minimal
- Add higher-level repository/service abstractions in your main project

---

## 12) Common Integration Mistakes

- Ignoring return `Result` from SQL calls
- Mixing SQL concatenation and parameterized style
- Sharing one connection concurrently across threads
- Catching all exceptions too early and losing DB context
- Running integration tests against a mutable shared DB without transaction rollback

---

## 13) Minimal Consumer Example

```cpp
#include "db/pg.hpp"
#include <vector>

int main() {
  db::PgConn db("host=127.0.0.1 port=5432 dbname=mydb user=myuser password=mypass");
  db::Tx tx(db);

  [[maybe_unused]] db::Result createResult = db.exec(
      "CREATE TABLE IF NOT EXISTS users(id SERIAL PRIMARY KEY, name TEXT NOT NULL)");

  [[maybe_unused]] db::Result insertResult = db.execParams(
      "INSERT INTO users(name) VALUES($1)", std::vector<std::string>{"Alice"});

  db::Result res = db.execParams(
      "SELECT name FROM users WHERE name=$1", std::vector<std::string>{"Alice"});

  tx.commit();
  return res.rows() > 0 ? 0 : 1;
}
```

---

If you want, this guide can be adapted into a project-specific version (folder layout, naming conventions, CI provider, and deployment environment).
