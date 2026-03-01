#include "db/pg.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

std::string getConnectionString() {
  const char* env = std::getenv("PG_CONNINFO");
  if (env != nullptr && env[0] != '\0') {
    return std::string(env);
  }
  return "host=127.0.0.1 port=5432 dbname=mydb user=myuser password=mypass";
}

}  // namespace

int main() {
  try {
    db::PgConn conn(getConnectionString());
    db::Tx tx(conn);

    [[maybe_unused]] db::Result createTableResult = conn.exec(
        "CREATE TABLE IF NOT EXISTS users("
        "id SERIAL PRIMARY KEY, "
        "name TEXT NOT NULL, "
        "age INT"
        ")");

    [[maybe_unused]] db::Result insertResult =
        conn.execParams("INSERT INTO users(name, age) VALUES($1, $2)",
                        std::vector<std::string>{"Alice", "31"});

    db::Result res =
        conn.execParams("SELECT name, age FROM users WHERE name=$1",
                        std::vector<std::string>{"Alice"});

    if (res.rows() != 1) {
      std::cerr << "Expected exactly 1 row, got " << res.rows() << '\n';
      return 1;
    }

    if (res.value(0, 0) != "Alice" || res.value(0, 1) != "31") {
      std::cerr << "Unexpected row values.\n";
      return 1;
    }

    // No commit: Tx destructor will ROLLBACK for deterministic tests.
    std::cout << "Integration smoke test passed.\n";
    return 0;
  } catch (const std::exception& ex) {
    std::cerr << "Integration smoke test failed: " << ex.what() << '\n';
    return 2;
  }
}
