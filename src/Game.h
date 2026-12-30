#pragma once
#include <QStringList>

struct Instance;
struct GamePlan {
    QString java, workingDirectory, error, detail;
    QStringList arguments;
};
namespace Game {
QString defaultMinecraftDirectory();
QString javaExecutable(const Instance& instance, const QString& sourceDirectory);
QString offlineUuid(const QString& username);
QString createSkinPack(const QString& sourceDirectory, const QString& minecraft,
                       const QString& skinPath, const QString& instanceDirectory);
GamePlan prepare(const Instance& instance, const QString& sourceDirectory,
                 const QString& instanceDirectory, const QString& username,
                 const QString& nativesDirectory, bool checkJava = true);
}
