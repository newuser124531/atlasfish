#pragma once
#include <QObject>
#include <QByteArray>
#include <QString>
#include <functional>

namespace sailfish
{
namespace review
{
enum class Call { Reviews, Account, Sign, Submit, Revoke };
enum class SecretOp { Read, Store, Remove };
using Reply = std::function<void(int, QByteArray const &)>;
using SecretReply = std::function<void(bool, QByteArray const &)>;

class Services : public QObject
{
public:
  std::function<void()> networkChanged;
  virtual bool online() const = 0;
  virtual void cancelRead() = 0;
  virtual void request(Call call, QByteArray const & data, Reply done) = 0;
  virtual void secret(SecretOp op, QByteArray const & data, SecretReply done) = 0;
  virtual bool launch(QString const & state) = 0;
};
Services * createServices();
}
}
