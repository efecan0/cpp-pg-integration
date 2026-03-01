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

    [[maybe_unused]] db::Result insertResult = conn.execParams(
        "INSERT INTO users(name, age) VALUES($1, $2)",
        std::vector<std::string>{"Brocan", "24"});

    db::Result res =
        conn.execParams("SELECT name, age FROM users WHERE name=$1",
                        std::vector<std::string>{"Brocan"});

    if (res.rows() > 0) {
      std::cout << "User: " << res.value(0, 0) << ", age: " << res.value(0, 1)
                << '\n';
    } else {
      std::cout << "No rows found.\n";
    }

    tx.commit();
    std::cout << "Example finished successfully.\n";
    return 0;
  } catch (const db::PgError& ex) {
    std::cerr << "Database error: " << ex.what() << '\n';
    return 2;
  } catch (const std::exception& ex) {
    std::cerr << "Unexpected error: " << ex.what() << '\n';
    return 3;
  }
}
