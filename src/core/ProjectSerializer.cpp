#include "ProjectSerializer.h"
#include "DemoData.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace nstl::cfd {

namespace {
// Field lists: each is used once for writing and once for reading, so the two can
// never drift apart. Missing keys keep their default, which keeps old files readable.
#define FVM_FIELDS(X) X(spatialScheme) X(gradientScheme) X(divergenceScheme) X(laplacianScheme) X(interpolationScheme) X(temporalScheme) X(pressureVelocityCoupling) X(linearSolverPressure) X(linearSolverVelocity) X(preconditioner) X(solverTolerance) X(relativeTolerance) X(maxLinearIterations) X(underRelaxationPressure) X(underRelaxationVelocity) X(underRelaxationTurbulence) X(pressureCorrectionIterations)
#define FEM_FIELDS(X) X(elementOrder) X(stabilization) X(linearSolver) X(nonlinearSolver) X(preconditioner) X(convergenceTolerance) X(maxNonlinearIterations) X(relaxationFactor)
#define FDM_FIELDS(X) X(structuredGridConfig) X(finiteDifferenceScheme) X(spatialAccuracyOrder) X(schemeClass) X(timeIntegrationScheme) X(stencilWidth) X(shockCapturingFilter)
#define FIELD_FIELDS(X) X(velocityX) X(velocityY) X(velocityZ) X(pressure) X(temperature) X(density) X(turbulentKineticEnergy) X(turbulentDissipationRate) X(specificDissipationRate) X(phaseVolumeFraction)
#define RESULTS_FIELDS(X) X(selectedVariable) X(showScalarContours) X(showVectorPlot) X(showStreamlines) X(showMeshOverlay) X(showSurface) X(showSlicePlane) X(slicePlaneAxis) X(slicePlanePosition) X(showIsoSurface) X(isoValueNormalized) X(probeEnabled) X(colorMap) X(autoScale) X(minValue) X(maxValue) X(contourLevels) X(showLegend) X(opacity) X(timeStepIndex)
#define OUTPUTS_FIELDS(X) X(minFieldValue) X(maxFieldValue) X(avgFieldValue) X(massFlowRate) X(pressureDrop) X(liftCoefficient) X(dragCoefficient) X(forceX) X(forceY) X(momentZ) X(heatTransferRate)
#define RESIDUAL_FIELDS(X) X(iteration) X(time) X(continuity) X(velocityX) X(velocityY) X(velocityZ) X(pressure) X(hasThermal) X(temperature) X(energy) X(hasTurbulence) X(k) X(epsilon) X(omega)
#define TURB_FIELDS(X) X(cmu) X(c1Eps) X(c2Eps) X(sigmaK) X(sigmaEps) X(betaStar) X(csSmagorinsky) X(cwWale) X(ckDynamic) X(cb1) X(cb2)
#define MATERIAL_T_FIELDS(X) X(viscosityLaw) X(sutherlandConstant) X(powerLawExponent) X(conductivitySlope) X(specificHeatSlope)
#define BC_T_FIELDS(X) X(turbulenceSpecMethod) X(turbulenceIntensity) X(turbulenceLengthScale) X(turbulentKineticEnergy) X(turbulentDissipationRate) X(specificDissipationRate)

void readValue(const QJsonValue& v, double& t) { if (v.isDouble()) t = v.toDouble(); }
void readValue(const QJsonValue& v, int& t) { if (v.isDouble()) t = v.toInt(t); }
void readValue(const QJsonValue& v, bool& t) { if (v.isBool()) t = v.toBool(); }
void readValue(const QJsonValue& v, QString& t) { if (v.isString()) t = v.toString(); }

#define WRITE_ONE(f) o[#f] = s.f;
#define READ_ONE(f) readValue(o[#f], s.f);
#define DEFINE_JSON(Type, NAME) \
    void write(QJsonObject& o, const Type& s) { NAME##_FIELDS(WRITE_ONE) } \
    void read(const QJsonObject& o, Type& s) { NAME##_FIELDS(READ_ONE) }
DEFINE_JSON(FvmNumericalSettings, FVM)
DEFINE_JSON(FemNumericalSettings, FEM)
DEFINE_JSON(FdmNumericalSettings, FDM)
DEFINE_JSON(FieldValues, FIELD)
DEFINE_JSON(ResultsConfig, RESULTS)
DEFINE_JSON(EngineeringOutputs, OUTPUTS)
DEFINE_JSON(ResidualPoint, RESIDUAL)
DEFINE_JSON(PhysicsConfig, TURB)
DEFINE_JSON(MaterialProperties, MATERIAL_T)
DEFINE_JSON(BoundaryConditionEntry, BC_T)

template <typename T>
QJsonObject toObject(const T& s) { QJsonObject o; write(o, s); return o; }

QJsonObject projectToObj(const CfdProject& p) {
    QJsonObject root;
    root["schemaVersion"] = p.schemaVersion;

    QJsonObject info;
    info["id"] = p.projectInfo.id;
    info["name"] = p.projectInfo.name;
    info["description"] = p.projectInfo.description;
    info["numericalMethod"] = methodToString(p.projectInfo.numericalMethod);
    info["solverEngine"] = engineToString(p.projectInfo.solverEngine);
    info["simulationCategory"] = p.projectInfo.simulationCategory;
    info["unitSystem"] = p.projectInfo.unitSystem;
    info["createdAt"] = p.projectInfo.createdAt;
    info["updatedAt"] = p.projectInfo.updatedAt;
    info["isDemo"] = p.projectInfo.isDemo;
    root["projectInfo"] = info;

    QJsonObject mesh;
    mesh["loaded"] = p.mesh.loaded;
    mesh["fileName"] = p.mesh.fileName;
    mesh["fileSizeBytes"] = static_cast<qint64>(p.mesh.fileSizeBytes);
    mesh["format"] = p.mesh.format;
    mesh["sampleGeometryType"] = static_cast<int>(p.mesh.sampleGeometryType);
    mesh["nodeCount"] = p.mesh.nodeCount;
    mesh["cellCount"] = p.mesh.cellCount;
    mesh["faceCount"] = p.mesh.faceCount;
    mesh["gridStructure"] = p.mesh.gridStructure;
    QJsonArray regArr;
    for (const auto& r : p.mesh.regions) {
        QJsonObject ro;
        ro["id"] = r.id; ro["name"] = r.name; ro["type"] = r.type;
        ro["cellCount"] = r.cellCount; ro["volume"] = r.volume;
        ro["visible"] = r.visible; ro["materialId"] = r.materialId;
        regArr.append(ro);
    }
    mesh["regions"] = regArr;
    mesh["qualityStatus"] = p.mesh.quality.status;
    mesh["qualityCheckedAt"] = p.mesh.quality.checkedAt;
    QJsonArray patchArr;
    for (const auto& pt : p.mesh.patches) {
        QJsonObject po;
        po["id"] = pt.id; po["name"] = pt.name; po["category"] = pt.category;
        po["faceCount"] = pt.faceCount; po["area"] = pt.area;
        po["color"] = pt.color; po["visible"] = pt.visible;
        patchArr.append(po);
    }
    mesh["patches"] = patchArr;
    root["mesh"] = mesh;

    QJsonObject phys;
    phys["simulationType"] = p.physics.simulationType;
    phys["flowType"] = p.physics.flowType;
    phys["flowRegime"] = p.physics.flowRegime;
    phys["turbulenceFamily"] = p.physics.turbulenceFamily;
    phys["ransModel"] = p.physics.ransModel;
    phys["lesModel"] = p.physics.lesModel;
    phys["heatTransferEnabled"] = p.physics.heatTransferEnabled;
    phys["energyEquation"] = p.physics.energyEquation;
    phys["heatTransferMode"] = p.physics.heatTransferMode;
    phys["multiphaseMode"] = p.physics.multiphaseMode;
    phys["gravityEnabled"] = p.physics.gravityEnabled;
    phys["gravityX"] = p.physics.gravityX;
    phys["gravityY"] = p.physics.gravityY;
    phys["gravityZ"] = p.physics.gravityZ;
    write(phys, p.physics);
    QJsonArray phases;
    for (const auto& ph : p.physics.phases) {
        phases.append(QJsonObject{{"id", ph.id}, {"name", ph.name}, {"materialId", ph.materialId},
                                  {"role", ph.role}, {"surfaceTension", ph.surfaceTension}});
    }
    phys["phases"] = phases;
    root["physics"] = phys;

    QJsonArray mats;
    for (const auto& m : p.materials) {
        QJsonObject mo;
        mo["id"] = m.id; mo["name"] = m.name; mo["category"] = m.category;
        mo["isPredefined"] = m.isPredefined; mo["density"] = m.density;
        mo["dynamicViscosity"] = m.dynamicViscosity; mo["kinematicViscosity"] = m.kinematicViscosity;
        mo["specificHeat"] = m.specificHeat; mo["thermalConductivity"] = m.thermalConductivity;
        mo["molecularWeight"] = m.molecularWeight; mo["gasConstant"] = m.gasConstant;
        mo["gamma"] = m.gamma; mo["temperatureDependent"] = m.temperatureDependent;
        mo["referenceTemp"] = m.referenceTemp;
        write(mo, m);
        mats.append(mo);
    }
    root["materials"] = mats;

    QJsonObject bcs;
    for (auto it = p.boundaryConditions.begin(); it != p.boundaryConditions.end(); ++it) {
        const auto& bc = it.value();
        QJsonObject bo;
        bo["patchId"] = bc.patchId; bo["type"] = bc.type; bo["assigned"] = bc.assigned;
        bo["velocitySpecification"] = bc.velocitySpecification;
        bo["velocityMagnitude"] = bc.velocityMagnitude;
        bo["velocityX"] = bc.velocityX; bo["velocityY"] = bc.velocityY; bo["velocityZ"] = bc.velocityZ;
        bo["staticPressure"] = bc.staticPressure; bo["temperature"] = bc.temperature;
        bo["massFlowRate"] = bc.massFlowRate; bo["heatFlux"] = bc.heatFlux;
        bo["phaseVolumeFraction"] = bc.phaseVolumeFraction;
        write(bo, bc);
        bcs[it.key()] = bo;
    }
    root["boundaryConditions"] = bcs;

    QJsonObject sc;
    sc["maxIterations"] = p.solverConfig.maxIterations;
    sc["convergenceCriteria"] = p.solverConfig.convergenceCriteria;
    sc["startTime"] = p.solverConfig.startTime;
    sc["endTime"] = p.solverConfig.endTime;
    sc["timeStepSize"] = p.solverConfig.timeStepSize;
    sc["adaptiveTimeStepping"] = p.solverConfig.adaptiveTimeStepping;
    sc["maxCourantNumber"] = p.solverConfig.maxCourantNumber;
    sc["outputWriteInterval"] = p.solverConfig.outputWriteInterval;
    sc["executionMode"] = p.solverConfig.executionMode;
    sc["processorCount"] = p.solverConfig.processorCount;
    sc["decompositionMethod"] = p.solverConfig.decompositionMethod;
    root["solverConfig"] = sc;

    QJsonObject icRegions;
    for (auto it = p.initialConditions.regions.begin(); it != p.initialConditions.regions.end(); ++it) {
        icRegions[it.key()] = toObject(it.value());
    }
    root["initialConditions"] = QJsonObject{{"mode", p.initialConditions.mode},
                                            {"uniform", toObject(p.initialConditions.uniform)}, {"regions", icRegions}};
    root["numericalSettings"] = QJsonObject{{"fvm", toObject(p.numericalSettings.fvm)},
                                            {"fem", toObject(p.numericalSettings.fem)}, {"fdm", toObject(p.numericalSettings.fdm)}};
    QJsonObject res = toObject(p.resultsConfig);
    res["probePoint"] = QJsonArray{p.resultsConfig.probePoint[0], p.resultsConfig.probePoint[1], p.resultsConfig.probePoint[2]};
    root["resultsConfig"] = res;
    root["engineeringOutputs"] = toObject(p.engineeringOutputs);
    QJsonArray hist;
    for (const auto& pt : p.demoResidualHistory) hist.append(toObject(pt));
    root["demoResidualHistory"] = hist;
    QJsonObject tol;
    for (const auto& b : p.benchmarks) tol[b.id] = b.acceptanceTolerancePercent;
    root["benchmarkTolerances"] = tol;

    return root;
}

CfdProject objToProject(const QJsonObject& root) {
    const auto info = root["projectInfo"].toObject();
    const NumericalMethod method = methodFromString(info["numericalMethod"].toString("FVM"));
    CfdProject p = DemoData::createBlankProject(
        info["name"].toString("Imported Project"),
        info["description"].toString(),
        method,
        info["simulationCategory"].toString("Internal Flow"),
        info["unitSystem"].toString("SI (m, kg, s, K)"));

    if (!info["id"].toString().isEmpty()) p.projectInfo.id = info["id"].toString();
    p.projectInfo.isDemo = info["isDemo"].toBool(false);
    readValue(info["createdAt"], p.projectInfo.createdAt);
    readValue(info["updatedAt"], p.projectInfo.updatedAt);

    const auto meshObj = root["mesh"].toObject();
    if (meshObj["loaded"].toBool(false)) {
        const auto geomType = static_cast<SampleGeometryType>(meshObj["sampleGeometryType"].toInt(0));
        p.mesh = DemoData::sampleMesh(geomType);
        if (!meshObj["fileName"].toString().isEmpty()) {
            p.mesh.fileName = meshObj["fileName"].toString();
        }
        if (meshObj["fileSizeBytes"].isDouble()) p.mesh.fileSizeBytes = static_cast<qint64>(meshObj["fileSizeBytes"].toDouble());
        readValue(meshObj["qualityStatus"], p.mesh.quality.status);
        readValue(meshObj["qualityCheckedAt"], p.mesh.quality.checkedAt);
        const auto regArr = meshObj["regions"].toArray();
        if (!regArr.isEmpty()) {
            p.mesh.regions.clear();
            for (const auto& rv : regArr) {
                const auto ro = rv.toObject();
                p.mesh.regions.push_back({ro["id"].toString(), ro["name"].toString(), ro["type"].toString("fluid"),
                                          ro["cellCount"].toInt(), ro["volume"].toDouble(),
                                          ro["visible"].toBool(true), ro["materialId"].toString()});
            }
        }
        const auto patchArr = meshObj["patches"].toArray();
        if (!patchArr.isEmpty()) {
            p.mesh.patches.clear();
            for (const auto& pv : patchArr) {
                const auto po = pv.toObject();
                p.mesh.patches.push_back({po["id"].toString(), po["name"].toString(), po["category"].toString(),
                                          po["faceCount"].toInt(), po["area"].toDouble(),
                                          po["color"].toString("#64748b"), po["visible"].toBool(true)});
            }
        }
    }

    const auto phys = root["physics"].toObject();
    if (!phys.isEmpty()) {
        p.physics.simulationType = phys["simulationType"].toString(p.physics.simulationType);
        p.physics.flowType = phys["flowType"].toString(p.physics.flowType);
        p.physics.flowRegime = phys["flowRegime"].toString(p.physics.flowRegime);
        p.physics.turbulenceFamily = phys["turbulenceFamily"].toString(p.physics.turbulenceFamily);
        p.physics.ransModel = phys["ransModel"].toString(p.physics.ransModel);
        p.physics.lesModel = phys["lesModel"].toString(p.physics.lesModel);
        p.physics.heatTransferEnabled = phys["heatTransferEnabled"].toBool(false);
        p.physics.energyEquation = phys["energyEquation"].toBool(false);
        p.physics.heatTransferMode = phys["heatTransferMode"].toString("none");
        p.physics.multiphaseMode = phys["multiphaseMode"].toString("single");
        p.physics.gravityEnabled = phys["gravityEnabled"].toBool(false);
        p.physics.gravityX = phys["gravityX"].toDouble(0.0);
        p.physics.gravityY = phys["gravityY"].toDouble(-9.81);
        p.physics.gravityZ = phys["gravityZ"].toDouble(0.0);
        read(phys, p.physics);
        if (phys["phases"].isArray()) {
            p.physics.phases.clear();
            for (const auto& v : phys["phases"].toArray()) {
                const auto o = v.toObject();
                p.physics.phases.push_back({o["id"].toString(), o["name"].toString(), o["materialId"].toString(),
                                            o["role"].toString("secondary"), o["surfaceTension"].toDouble(0.072)});
            }
        }
    }

    const auto mats = root["materials"].toArray();
    if (!mats.isEmpty()) {
        p.materials.clear();
        for (const auto& mv : mats) {
            const auto mo = mv.toObject();
            p.materials.push_back({mo["id"].toString(), mo["name"].toString(), mo["category"].toString("fluid"),
                                   mo["isPredefined"].toBool(false), mo["density"].toDouble(1.2),
                                   mo["dynamicViscosity"].toDouble(1.8e-5), mo["kinematicViscosity"].toDouble(1.5e-5),
                                   mo["specificHeat"].toDouble(1005.0), mo["thermalConductivity"].toDouble(0.025),
                                   mo["molecularWeight"].toDouble(28.97), mo["gasConstant"].toDouble(287.0),
                                   mo["gamma"].toDouble(1.4), mo["temperatureDependent"].toBool(false),
                                   mo["referenceTemp"].toDouble(293.15)});
            read(mo, p.materials.last());
        }
    }

    const auto bcs = root["boundaryConditions"].toObject();
    for (auto it = bcs.begin(); it != bcs.end(); ++it) {
        const auto bo = it.value().toObject();
        auto bc = DemoData::createDefaultBc(bo["patchId"].toString(it.key()));
        bc.type = bo["type"].toString("no_slip_wall");
        bc.assigned = bo["assigned"].toBool(true);
        bc.velocitySpecification = bo["velocitySpecification"].toString("magnitude");
        bc.velocityMagnitude = bo["velocityMagnitude"].toDouble(1.0);
        bc.velocityX = bo["velocityX"].toDouble(1.0);
        bc.velocityY = bo["velocityY"].toDouble(0.0);
        bc.velocityZ = bo["velocityZ"].toDouble(0.0);
        bc.staticPressure = bo["staticPressure"].toDouble(101325.0);
        bc.temperature = bo["temperature"].toDouble(293.15);
        bc.massFlowRate = bo["massFlowRate"].toDouble(0.1);
        bc.heatFlux = bo["heatFlux"].toDouble(0.0);
        bc.phaseVolumeFraction = bo["phaseVolumeFraction"].toDouble(1.0);
        read(bo, bc);
        p.boundaryConditions[it.key()] = bc;
    }

    const auto sc = root["solverConfig"].toObject();
    if (!sc.isEmpty()) {
        p.solverConfig.maxIterations = sc["maxIterations"].toInt(150);
        p.solverConfig.convergenceCriteria = sc["convergenceCriteria"].toDouble(1e-5);
        p.solverConfig.startTime = sc["startTime"].toDouble(0.0);
        p.solverConfig.endTime = sc["endTime"].toDouble(1.0);
        p.solverConfig.timeStepSize = sc["timeStepSize"].toDouble(0.01);
        p.solverConfig.adaptiveTimeStepping = sc["adaptiveTimeStepping"].toBool(false);
        p.solverConfig.maxCourantNumber = sc["maxCourantNumber"].toDouble(1.0);
        p.solverConfig.outputWriteInterval = sc["outputWriteInterval"].toInt(25);
        p.solverConfig.executionMode = sc["executionMode"].toString("serial");
        p.solverConfig.processorCount = sc["processorCount"].toInt(1);
        p.solverConfig.decompositionMethod = sc["decompositionMethod"].toString("scotch");
    }

    if (!root.contains("numericalSettings")) {
        // Written by an earlier version that did not store these parts. Factory demos
        // get theirs back; for other projects the defaults apply as before.
        for (const auto& d : DemoData::createDemoProjects()) {
            if (d.projectInfo.id != p.projectInfo.id) continue;
            p.initialConditions = d.initialConditions;
            p.numericalSettings = d.numericalSettings;
            p.resultsConfig = d.resultsConfig;
            p.engineeringOutputs = d.engineeringOutputs;
            p.demoResidualHistory = d.demoResidualHistory;
        }
        return p;
    }

    const auto ic = root["initialConditions"].toObject();
    readValue(ic["mode"], p.initialConditions.mode);
    read(ic["uniform"].toObject(), p.initialConditions.uniform);
    const auto icRegions = ic["regions"].toObject();
    for (auto it = icRegions.begin(); it != icRegions.end(); ++it) {
        read(it.value().toObject(), p.initialConditions.regions[it.key()]);
    }
    const auto num = root["numericalSettings"].toObject();
    read(num["fvm"].toObject(), p.numericalSettings.fvm);
    read(num["fem"].toObject(), p.numericalSettings.fem);
    read(num["fdm"].toObject(), p.numericalSettings.fdm);
    const auto res = root["resultsConfig"].toObject();
    read(res, p.resultsConfig);
    const auto probe = res["probePoint"].toArray();
    for (int i = 0; i < 3 && i < probe.size(); ++i) p.resultsConfig.probePoint[i] = probe[i].toDouble();
    const int lastStep = static_cast<int>(p.resultsConfig.availableTimeSteps.size()) - 1;
    p.resultsConfig.timeStepIndex = qBound(0, p.resultsConfig.timeStepIndex, lastStep);
    read(root["engineeringOutputs"].toObject(), p.engineeringOutputs);
    for (const auto& v : root["demoResidualHistory"].toArray()) {
        ResidualPoint pt;
        read(v.toObject(), pt);
        p.demoResidualHistory.push_back(pt);
    }
    const auto tol = root["benchmarkTolerances"].toObject();
    for (auto& b : p.benchmarks) readValue(tol[b.id], b.acceptanceTolerancePercent);
    return p;
}
} // namespace

QByteArray ProjectSerializer::toJson(const CfdProject& project) {
    return QJsonDocument(projectToObj(project)).toJson(QJsonDocument::Indented);
}

bool ProjectSerializer::fromJson(const QByteArray& bytes, CfdProject& outProject, QString* errorMsg) {
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorMsg) *errorMsg = "Invalid JSON: " + err.errorString();
        return false;
    }
    const auto obj = doc.object();
    if (!obj.contains("projectInfo")) {
        if (errorMsg) *errorMsg = "JSON does not contain NSTL CFD projectInfo.";
        return false;
    }
    outProject = objToProject(obj);
    return true;
}

QString ProjectSerializer::storageFilePath() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/nstl_cfd_workspace.json";
}

void ProjectSerializer::saveWorkspace(const QVector<CfdProject>& projects, const QString& activeId) {
    QJsonObject root;
    root["activeProjectId"] = activeId;
    QJsonArray arr;
    for (const auto& p : projects) {
        arr.append(projectToObj(p));
    }
    root["projects"] = arr;

    QFile f(storageFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }
}

bool ProjectSerializer::loadWorkspace(QVector<CfdProject>& outProjects, QString& outActiveId) {
    QFile f(storageFilePath());
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    const auto root = doc.object();
    const auto arr = root["projects"].toArray();
    if (arr.isEmpty()) return false;

    outProjects.clear();
    for (const auto& v : arr) {
        outProjects.push_back(objToProject(v.toObject()));
    }
    outActiveId = root["activeProjectId"].toString();
    return !outProjects.isEmpty();
}

} // namespace nstl::cfd
