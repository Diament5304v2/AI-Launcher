#pragma once
#include <QStringList>
#include <QVector>

struct Instance;
struct GamePlan {
    QString java, workingDirectory, error, detail;
    QStringList arguments;
};
struct JavaRuntime {
    QString path;
    int major = 0;
};
namespace Game {
// Java runtimes found in the package, JAVA_HOME, the system locations and PATH.
QVector<JavaRuntime> javaRuntimes();
// The exact major version if present, otherwise the closest newer one.
QString selectJava(const QVector<JavaRuntime>& runtimes, int requiredMajor);
QString defaultMinecraftDirectory();
QString javaExecutable(const Instance& instance, const QString& sourceDirectory);
QString offlineUuid(const QString& username);
QString createSkinPack(const QString& sourceDirectory, const QString& minecraft,
                       const QString& skinPath, const QString& instanceDirectory);
GamePlan prepare(const Instance& instance, const QString& sourceDirectory,
                 const QString& instanceDirectory, const QString& username,
                 const QString& nativesDirectory, bool checkJava = true);
}
