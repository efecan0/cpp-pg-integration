#include "pg.hpp"

#include <cstddef>
#include <sstream>
#include <utility>

namespace db {

namespace {

[[nodiscard]] std::string buildSqlErrorMessage(const std::string& prefix,
                                               const std::string& sql,
                                               const std::string& detail) {
  std::ostringstream oss;
  oss << prefix;
  if (!sql.empty()) {
    oss << " [sql=\"" << sql << "\"]";
  }
  if (!detail.empty()) {
    oss << " -> " << detail;
  }
  return oss.str();
}

}  // namespace

PgError::PgError(const std::string& message) : std::runtime_error(message) {}

Result::Result(PGresult* result) : result_(result) {
  if (result_ == nullptr) {
    throw PgError("Result initialization failed: PGresult is null.");
  }
}

Result::~Result() {
  if (result_ != nullptr) {
    PQclear(result_);
    result_ = nullptr;
  }
}

Result::Result(Result&& other) noexcept : result_(other.result_) {
  other.result_ = nullptr;
}

Result& Result::operator=(Result&& other) noexcept {
  if (this == &other) {
    return *this;
  }

  if (result_ != nullptr) {
    PQclear(result_);
  }

  result_ = other.result_;
  other.result_ = nullptr;
  return *this;
}

int Result::rows() const noexcept { return PQntuples(result_); }

int Result::cols() const noexcept { return PQnfields(result_); }

ExecStatusType Result::status() const noexcept { return PQresultStatus(result_); }

void Result::validateCellIndices(int row, int col) const {
  if (row < 0 || row >= rows() || col < 0 || col >= cols()) {
    throw PgError("Result index out of range.");
  }
}

bool Result::isNull(int row, int col) const {
  validateCellIndices(row, col);
  return PQgetisnull(result_, row, col) != 0;
}

std::optional<std::string> Result::valueOpt(int row, int col) const {
  validateCellIndices(row, col);
  if (PQgetisnull(result_, row, col) != 0) {
    return std::nullopt;
  }
  return std::string(PQgetvalue(result_, row, col));
}

std::string Result::value(int row, int col) const {
  auto maybeValue = valueOpt(row, col);
  if (!maybeValue.has_value()) {
    throw PgError("Requested non-null value from NULL cell.");
  }
  return *maybeValue;
}

PgConn::PgConn(const std::string& connInfo) : conn_(PQconnectdb(connInfo.c_str())) {
  if (conn_ == nullptr) {
    throw PgError("Connection failed: PQconnectdb returned null.");
  }

  if (PQstatus(conn_) != CONNECTION_OK) {
    const std::string err = PQerrorMessage(conn_);
    PQfinish(conn_);
    conn_ = nullptr;
    throw PgError(buildSqlErrorMessage("Connection failed", "", err));
  }
}

PgConn::~PgConn() {
  if (conn_ != nullptr) {
    PQfinish(conn_);
    conn_ = nullptr;
  }
}

PgConn::PgConn(PgConn&& other) noexcept : conn_(other.conn_) { other.conn_ = nullptr; }

PgConn& PgConn::operator=(PgConn&& other) noexcept {
  if (this == &other) {
    return *this;
  }

  if (conn_ != nullptr) {
    PQfinish(conn_);
  }

  conn_ = other.conn_;
  other.conn_ = nullptr;
  return *this;
}

Result PgConn::exec(const std::string& sql) const {
  ensureConnectionOpen();
  return makeResultOrThrow(PQexec(conn_, sql.c_str()), sql);
}

Result PgConn::execParams(const std::string& sql,
                          const std::vector<std::string>& params) const {
  std::vector<std::optional<std::string>> nullableParams;
  nullableParams.reserve(params.size());
  for (const auto& param : params) {
    nullableParams.emplace_back(param);
  }
  return execParams(sql, nullableParams);
}

Result PgConn::execParams(
    const std::string& sql,
    const std::vector<std::optional<std::string>>& params) const {
  ensureConnectionOpen();

  std::vector<const char*> values;
  values.reserve(params.size());

  for (const auto& param : params) {
    values.push_back(param.has_value() ? param->c_str() : nullptr);
  }

  PGresult* rawResult =
      PQexecParams(conn_, sql.c_str(), static_cast<int>(params.size()), nullptr,
                   values.data(), nullptr, nullptr, 0);
  return makeResultOrThrow(rawResult, sql);
}

PGconn* PgConn::nativeHandle() const noexcept { return conn_; }

Result PgConn::makeResultOrThrow(PGresult* result,
                                 const std::string& contextSql) const {
  if (result == nullptr) {
    throw PgError(buildSqlErrorMessage("SQL execution failed", contextSql,
                                       lastErrorMessage()));
  }

  const ExecStatusType resultStatus = PQresultStatus(result);
  const bool ok = (resultStatus == PGRES_COMMAND_OK) ||
                  (resultStatus == PGRES_TUPLES_OK);

  if (!ok) {
    const std::string err = PQresultErrorMessage(result);
    PQclear(result);
    throw PgError(buildSqlErrorMessage("SQL execution failed", contextSql, err));
  }

  return Result(result);
}

std::string PgConn::lastErrorMessage() const {
  if (conn_ == nullptr) {
    return "Connection handle is null.";
  }
  return PQerrorMessage(conn_);
}

void PgConn::ensureConnectionOpen() const {
  if (conn_ == nullptr) {
    throw PgError("Connection is not initialized.");
  }
}

Tx::Tx(PgConn& db) : db_(db) { db_.exec("BEGIN"); }

Tx::~Tx() {
  if (!committed_) {
    try {
      db_.exec("ROLLBACK");
    } catch (...) {
      // Destructors must not throw.
    }
  }
}

void Tx::commit() {
  if (committed_) {
    throw PgError("Transaction already committed.");
  }
  db_.exec("COMMIT");
  committed_ = true;
}

}  // namespace db
