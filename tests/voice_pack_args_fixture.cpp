#include "sailfish/voice_packs.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <iostream>

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  if (argc != 3) return 2;
  QFile row(argv[1]);
  if (!row.open(QIODevice::ReadOnly)) return 2;
  sailfish::VoicePacks packs;
  auto args = packs.ArgsFor(QJsonDocument::fromJson(row.readAll()).toVariant().toMap(), argv[2]);
  if (args.isEmpty()) return 1;
  std::cout << QJsonDocument::fromVariant(args).toJson(QJsonDocument::Compact).constData();
}
