#pragma once
#include <QObject>
#include <QByteArray>
#include <QString>
#include <functional>

namespace sailfish
{
namespace review
{
// Public app registration, shared by the two sign-in paths. Only forks need an override.
#ifndef ATLASFISH_MANGROVE_CLIENT_ID
#define ATLASFISH_MANGROVE_CLIENT_ID "34505a6a-69ea-4c3b-9d7b-f694983231b0"
#endif
constexpr char kClientId[] = ATLASFISH_MANGROVE_CLIENT_ID;
enum class Call { Reviews, Account, Sign, Submit, Revoke, Exchange };
enum class SecretOp { Read, ReadQuiet, Store, Remove };
constexpr int kSecretNotFound = -2;
using Reply = std::function<void(int, QByteArray const &)>;
// Zero indicates success. A missing entry is distinct from other Sailfish errors.
using SecretReply = std::function<void(int, QByteArray const &)>;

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
