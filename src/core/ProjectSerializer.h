#pragma once

#include "CfdTypes.h"
#include <QString>
#include <QVector>

namespace nstl::cfd {

class ProjectSerializer {
public:
    static QByteArray toJson(const CfdProject& project);
    static bool fromJson(const QByteArray& bytes, CfdProject& outProject, QString* errorMsg = nullptr);

    static QString storageFilePath();
    static void saveWorkspace(const QVector<CfdProject>& projects, const QString& activeId);
    static bool loadWorkspace(QVector<CfdProject>& outProjects, QString& outActiveId);
};

} // namespace nstl::cfd
