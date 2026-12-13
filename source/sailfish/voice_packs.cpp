#include "sailfish/voice_packs.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QRegularExpression>
#include <QSet>
#include <QtEndian>
#include <algorithm>
namespace sailfish {
namespace {
QString const kBundled=QStringLiteral("/usr/share/atlasfish/voice/model");
QString const kEngine=QStringLiteral("/usr/bin/atlasfish-neural-tts");
QString const kInstaller=QStringLiteral("/usr/bin/atlasfish-voice-install");
QString S(QVariantMap const & m,char const * k){return m.value(QString::fromLatin1(k)).toString();}
bool Safe(QString const & v){static QRegularExpression const re(QStringLiteral("^[A-Za-z0-9_.-]{1,240}$"));return v!="."&&v!=".."&&re.match(v).hasMatch();}
bool Sha(QString const & v){static QRegularExpression const re(QStringLiteral("^[0-9a-f]{64}$"));return re.match(v).hasMatch();}
QString Read(QString const & path,qint64 cap){QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>cap||QFileInfo(path).isSymLink())return {};return QString::fromUtf8(f.readAll());}
bool PlayableWave(QString const & path){
  QFile file(path); if(!file.open(QIODevice::ReadOnly)||file.size()<=44||file.size()>4000000)return false;
  auto data=file.readAll();if(data.left(4)!="RIFF"||data.mid(8,4)!="WAVE")return false;
  auto bytes=reinterpret_cast<uchar const *>(data.constData());quint32 rate=0,length=0;
  for(int i=12;i+8<=data.size();){auto n=qFromLittleEndian<quint32>(bytes+i+4);if(n>static_cast<quint32>(data.size()-i-8))return false;
    auto b=bytes+i+8;auto kind=data.mid(i,4);
    if(kind=="fmt "){if(n<16||qFromLittleEndian<quint16>(b)!=1||qFromLittleEndian<quint16>(b+2)!=1||qFromLittleEndian<quint16>(b+14)!=16)return false;rate=qFromLittleEndian<quint32>(b+4);}
    if(kind=="data")length=n;i+=8+static_cast<int>(n)+(n&1);
  }
  return length>0&&!(length&1)&&rate>=8000&&rate<=48000;
}
QVariantMap Receipt(QString const & dir){return QJsonDocument::fromJson(Read(dir+"/installed.json",65536).toUtf8()).toVariant().toMap();}
}
VoicePacks::VoicePacks(QObject * parent):QObject(parent){
  auto raw=QJsonDocument::fromJson(Read(QStringLiteral("/usr/share/atlasfish/voice/catalogue.json"),512*1024).toUtf8()).toVariant().toList();
  QSet<QString> codes;
  for(auto const & value:raw){auto r=value.toMap();auto code=S(r,"code"),pack=S(r,"pack"),kind=S(r,"kind");
    if(!Safe(code)||!Safe(pack)||codes.contains(code)|| (kind!="piper"&&kind!="lexicon"&&kind!="supertonic"))continue;
    auto files=r.value("files").toList();bool valid=!files.isEmpty();for(auto const & f:files)valid=valid&&Safe(f.toString());if(!valid)continue;
    codes.insert(code);m_rows.append(r);
  }
  if (codes.size() != 26)
    m_error = QStringLiteral("cmf_voice_catalogue_error");
  // Never lose the previously bundled working English voice because the catalogue is damaged.
  if(!codes.contains("en"))m_rows.prepend(QVariantMap{{"code","en"},{"name","English"},{"voice","Cori"},{"pack","bundled-cori"},{"kind","piper"},{"files",QVariantList{QStringLiteral("en_GB-cori-medium.onnx"),QStringLiteral("tokens.txt")}},{"bundled",true},{"road",true},{"sample","In two hundred metres, turn left."}});
  m_timer.setSingleShot(true);
  connect(&m_timer,&QTimer::timeout,this,[this]{m_error=QStringLiteral("cmf_voice_failed");m_cancelled=true;m_process.kill();});
  connect(&m_process,&QProcess::readyReadStandardOutput,this,&VoicePacks::ReadOutput);
  connect(&m_process,static_cast<void(QProcess::*)(int,QProcess::ExitStatus)>(&QProcess::finished),this,&VoicePacks::Finished);
  connect(&m_process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){if(e==QProcess::FailedToStart)Reset(QStringLiteral("cmf_voice_failed"));});
  m_process.setStandardErrorFile(QStringLiteral("/dev/null"));
}
VoicePacks::~VoicePacks(){m_process.disconnect(this);m_timer.stop();if(m_process.state()!=QProcess::NotRunning){m_process.kill();m_process.waitForFinished(1500);}}
QString VoicePacks::Root() const {auto p=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);return p.isEmpty()?QString():p+"/voice-packs";}
QVariantMap VoicePacks::Row(QString const & code) const{for(auto const & v:m_rows)if(S(v.toMap(),"code")==code)return v.toMap();return {};}
QString VoicePacks::Directory(QVariantMap const & r) const{if(r.value("bundled").toBool())return kBundled;auto pack=S(r,"pack");auto root=Root();return root.isEmpty()||!Safe(pack)?QString():root+"/"+pack;}
bool VoicePacks::Check(QVariantMap const & r,QString const & dir,bool receipt)const{
  if(r.isEmpty()||dir.isEmpty()||QFileInfo(dir).isSymLink()||!QFileInfo(dir).isDir())return false;
  if(!r.value("bundled").toBool()&&receipt){auto actual=Receipt(dir),asset=r.value("asset").toMap();auto sha=S(actual,"sha256");if(asset.isEmpty()||S(actual,"pack")!=S(r,"pack")||actual.value("id").toLongLong()!=asset.value("id").toLongLong()||!Sha(sha))return false;if(!Sha(S(asset,"sha256"))||sha!=S(asset,"sha256"))return false;}
  for(auto const & value:r.value("files").toList()){auto file=QFileInfo(dir+"/"+value.toString());if(!file.isFile()||file.isSymLink()||!file.isReadable()||file.size()<=0)return false;}
  if(S(r,"kind")=="piper"){auto data=QFileInfo(dir+"/espeak-ng-data");auto fallback=QFileInfo(kBundled+"/espeak-ng-data");if(data.isSymLink()||(!data.isDir()&&!fallback.isDir()))return false;}
  return true;
}
bool VoicePacks::Available(QString const & code)const{auto r=Row(code);return QFileInfo(kEngine).isExecutable()&&QFileInfo(QStringLiteral("/usr/bin/atlasfish-voice-player")).isExecutable()&&Check(r,Directory(r),true);}
bool VoicePacks::Road(QString const & code)const{return Row(code).value("road").toBool();}
QString VoicePacks::Name(QString const & code)const{return S(Row(code),"name");}
QString VoicePacks::Sample(QString const & code)const{return S(Row(code),"sample");}
QVariantList VoicePacks::Rows() const {QVariantList list;for(auto const & value:m_rows){auto r=value.toMap();auto code=S(r,"code");auto asset=r.value("asset").toMap();r.insert("installed",Available(code));r.insert("hasFiles",!r.value("bundled").toBool() && QFileInfo(Directory(r)).isDir());r.insert("downloadable",!asset.isEmpty()&&Sha(S(asset,"sha256"))&&!r.value("bundled").toBool());r.insert("bytes",asset.value("size"));r.insert("publisherHash",!S(asset,"sha256").isEmpty());r.remove("asset");r.remove("files");list.append(r);}return list;}
QStringList VoicePacks::ArgsFor(QVariantMap const & r,QString const & dir)const{
  if(!Check(r,dir,false))return {};
  auto file=[&dir](QString const & n){return dir+"/"+n;};auto kind=S(r,"kind");
  if(kind=="supertonic")return {"--supertonic-duration-predictor="+file("duration_predictor.int8.onnx"),"--supertonic-text-encoder="+file("text_encoder.int8.onnx"),"--supertonic-vector-estimator="+file("vector_estimator.int8.onnx"),"--supertonic-vocoder="+file("vocoder.int8.onnx"),"--supertonic-tts-json="+file("tts.json"),"--supertonic-unicode-indexer="+file("unicode_indexer.bin"),"--supertonic-voice-style="+file("voice.bin"),"--sid=0","--lang="+S(r,"code")};
  auto model=r.value("files").toList().first().toString();QStringList args{"--vits-model="+file(model),"--vits-tokens="+file("tokens.txt")};
  if(kind=="lexicon")args<<"--vits-lexicon="+file("lexicon.txt")<<"--tts-rule-fsts="+file("rule.fst");
  else args<<"--vits-data-dir="+(QFileInfo(file("espeak-ng-data")).isDir()?file("espeak-ng-data"):kBundled+"/espeak-ng-data");
  return args;
}
QStringList VoicePacks::Args(QString const & code) const {auto r=Row(code);return Available(code)?ArgsFor(r,Directory(r)):QStringList{};}
QString VoicePacks::Notices(QString const & code) const {
  auto r=Row(code);if(r.isEmpty())return {};auto dir=r.value("bundled").toBool()?QStringLiteral("/usr/share/atlasfish/voice/notices"):Directory(r)+"/notices";
  QStringList texts;QDir d(dir);qint64 total=0;for(auto const & entry:d.entryInfoList(QDir::Files|QDir::NoSymLinks,QDir::Name)){if(entry.size()>1024*1024||total+entry.size()>2*1024*1024)continue;auto text=Read(entry.absoluteFilePath(),1024*1024);if(!text.isEmpty()){texts<<entry.fileName()+"\n\n"+text;total+=entry.size();}}
  return texts.join(QStringLiteral("\n\n----------------\n\n"));
}
void VoicePacks::Install(QString const & code,bool allowMissingDigest){
  Q_UNUSED(allowMissingDigest);
  if(Busy())return;auto r=Row(code),asset=r.value("asset").toMap();auto pack=S(r,"pack"),sha=S(asset,"sha256");auto bytes=asset.value("size").toLongLong();
  if(r.isEmpty()||r.value("bundled").toBool()||asset.isEmpty()||!Safe(pack)||bytes<=0||bytes>512ll*1024*1024||!Sha(sha)){m_error="cmf_voice_failed";emit changed();return;}
  if(Available(code)){emit installed(code);return;}
  auto root=Root();if(root.isEmpty()||!QDir().mkpath(root)||QFileInfo(root).isSymLink()||!QFileInfo(kInstaller).isExecutable()){m_error="cmf_voice_failed";emit changed();return;}
  QStorageInfo storage(root);if(storage.isValid()&&storage.bytesAvailable()>=0&&storage.bytesAvailable()<bytes+512ll*1024*1024){m_error="routing_not_enough_space";emit changed();return;}
  m_stage.reset(new QTemporaryDir(root+"/.install-XXXXXX"));if(!m_stage->isValid()||!QDir().mkpath(m_stage->path()+"/payload")){Reset("cmf_voice_failed");return;}
  m_current=r;m_code=code;m_cancelled=false;m_error.clear();m_archiveHash.clear();m_buffer.clear();m_progress=0;m_phase=Downloading;m_status="downloading";
  QStringList args{pack,QString::number(bytes),sha,m_stage->path()+"/download.tar.bz2",m_stage->path()+"/payload"};
  for(auto const & f:r.value("files").toList())args<<f.toString();
  m_timer.start(1920000);m_process.start(kInstaller,args);emit changed();
}
void VoicePacks::ReadOutput(){
  auto bytes=m_process.readAllStandardOutput();if(m_phase!=Downloading)return;m_buffer+=bytes;if(m_buffer.size()>65536){m_buffer.clear();m_error="cmf_voice_failed";m_cancelled=true;m_process.kill();return;}
  int end;while((end=m_buffer.indexOf('\n'))>=0){auto line=QString::fromLatin1(m_buffer.left(end)).trimmed();m_buffer.remove(0,end+1);if(line.startsWith("P ")){bool ok=false;auto n=line.mid(2).toLongLong(&ok);auto total=m_current.value("asset").toMap().value("size").toLongLong();if(ok&&total>0)m_progress=std::clamp(double(n)/total,0.,1.);}else if(line=="X"){m_status="cmf_voice_testing";m_progress=1.;}else if(line.startsWith("OK ")&&Sha(line.mid(3)))m_archiveHash=line.mid(3);}
  emit changed();
}
void VoicePacks::Cancel(){if(!Busy())return;m_cancelled=true;m_error.clear();m_process.kill();if(m_process.state()==QProcess::NotRunning)Reset({});}
void VoicePacks::Finished(int code,QProcess::ExitStatus status){
  ReadOutput();m_timer.stop();if(m_phase==Idle)return;if(m_cancelled){Reset(m_error);return;}
  if(code!=0||status!=QProcess::NormalExit){Reset("cmf_voice_failed");return;}
  if(m_phase==Downloading){if(!Sha(m_archiveHash)||!Check(m_current,m_stage->path()+"/payload",false)){Reset("cmf_voice_failed");return;}m_probes.clear();for(auto const & v:m_rows)if(S(v.toMap(),"pack")==S(m_current,"pack"))m_probes.append(v);m_probe=0;m_phase=Probing;NextProbe();return;}
  auto wav=m_stage->path()+"/probe.wav";if(!PlayableWave(wav)){Reset("cmf_voice_failed");return;}QFile::remove(wav);++m_probe;NextProbe();
}
void VoicePacks::NextProbe(){if(m_probe>=m_probes.size()){Complete();return;}auto r=m_probes[m_probe].toMap();auto args=ArgsFor(r,m_stage->path()+"/payload");if(args.isEmpty()){Reset("cmf_voice_failed");return;}args.prepend("--num-threads=2");args<<"--output-filename="+m_stage->path()+"/probe.wav"<<S(r,"sample");m_status="cmf_voice_testing";m_timer.start(90000);m_process.start(kEngine,args);emit changed();}
void VoicePacks::Complete(){
  auto dir=m_stage->path()+"/payload",target=Directory(m_current);auto asset=m_current.value("asset").toMap();auto code=m_code;
  // Never advertise a voice until both extraction and a local synthesis probe have succeeded.
  QVariantMap rec{{"pack",S(m_current,"pack")},{"id",asset.value("id")},{"sha256",m_archiveHash},{"publisherHash",!S(asset,"sha256").isEmpty()},{"source",S(m_current,"source")}};
  QSaveFile f(dir+"/installed.json");auto bytes=QJsonDocument::fromVariant(rec).toJson();if(!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit()){Reset("cmf_voice_failed");return;}
  // Atomic publication; preserve a previous pack unless the replacement is ready.
  QString backup=m_stage->path()+"/previous";bool existed=QFileInfo(target).exists();if(QFileInfo(target).isSymLink()||(existed&&!QDir().rename(target,backup))){Reset("cmf_voice_failed");return;}
  if(!QDir().rename(dir,target)){if(existed&&!QDir().rename(backup,target))m_stage->setAutoRemove(false);Reset("cmf_voice_failed");return;}
  Reset({});emit catalogueChanged();emit installed(code);
}
void VoicePacks::Reset(QString const & error){auto copy=error;m_timer.stop();m_phase=Idle;m_status.clear();m_code.clear();m_progress=0;m_error=copy;m_current.clear();m_probes.clear();m_buffer.clear();m_stage.reset();m_cancelled=false;emit changed();}
void VoicePacks::Remove(QString const & code){if(Busy())return;auto r=Row(code);if(r.isEmpty()||r.value("bundled").toBool())return;auto dir=Directory(r);if(dir.isEmpty()||QFileInfo(dir).isSymLink()||!QDir(dir).removeRecursively()){m_error="cmf_voice_failed";emit changed();return;}m_error.clear();emit changed();emit catalogueChanged();}
}
