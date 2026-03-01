#pragma once

#include <libpq-fe.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace db {

class PgError : public std::runtime_error {
public:
  explicit PgError(const std::string& message);
};

class Result {
public:
  explicit Result(PGresult* result);
  ~Result();

  Result(const Result&) = delete;
  Result& operator=(const Result&) = delete;

  Result(Result&& other) noexcept;
  Result& operator=(Result&& other) noexcept;

  [[nodiscard]] int rows() const noexcept;
  [[nodiscard]] int cols() const noexcept;
  [[nodiscard]] ExecStatusType status() const noexcept;
  [[nodiscard]] bool isNull(int row, int col) const;
  [[nodiscard]] std::optional<std::string> valueOpt(int row, int col) const;
  [[nodiscard]] std::string value(int row, int col) const;

private:
  void validateCellIndices(int row, int col) const;

  PGresult* result_{nullptr};
};

class PgConn {
public:
  explicit PgConn(const std::string& connInfo);
  ~PgConn();

  PgConn(const PgConn&) = delete;
  PgConn& operator=(const PgConn&) = delete;

  PgConn(PgConn&& other) noexcept;
  PgConn& operator=(PgConn&& other) noexcept;

  [[nodiscard]] Result exec(const std::string& sql) const;
  [[nodiscard]] Result execParams(const std::string& sql,
                                  const std::vector<std::string>& params) const;
  [[nodiscard]] Result execParams(
      const std::string& sql,
      const std::vector<std::optional<std::string>>& params) const;

  [[nodiscard]] PGconn* nativeHandle() const noexcept;

private:
  [[nodiscard]] Result makeResultOrThrow(PGresult* result,
                                         const std::string& contextSql) const;
  [[nodiscard]] std::string lastErrorMessage() const;
  void ensureConnectionOpen() const;

  PGconn* conn_{nullptr};
};

class Tx {
public:
  explicit Tx(PgConn& db);
  ~Tx();

  Tx(const Tx&) = delete;
  Tx& operator=(const Tx&) = delete;

  Tx(Tx&&) = delete;
  Tx& operator=(Tx&&) = delete;

  void commit();

private:
  PgConn& db_;
  bool committed_{false};
};

}  // namespace db
