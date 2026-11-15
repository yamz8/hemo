#include "markers.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>

namespace {

// Units shared by many markers.
const QStringList CountKeys{"10^9/l", "10^3/ul", "k/ul", "/nl", "g/l", "thou/ul", "10^3/mm3", "k/mm3", "x10^9/l", "10^3/cmm",
                            "10^3/mcl", "tsd/ul", "giga/l", "mil/mm3"};
const QStringList PerMicrolitre{"/ul", "/mm3", "cells/ul", "/mcl", "cel/ul", "/cmm"};
const QStringList UnitsPerLitre{"u/l", "iu/l", "ui/l", "e/l", "ue/l", "u/i", "iu/i", "ед/л", "ме/л"};
const QStringList Micromolar{"umol/l", "mcmol/l", "мкмоль/л"};
const QStringList Millimolar{"mmol/l", "ммоль/л"};
const QStringList MgDl{"mg/dl", "mg%", "мг/дл"};
const QStringList GramsPerLitre{"g/l", "г/л"};
const QStringList GramsPerDl{"g/dl", "г/дл"};

Unit unit(const QString &label, QStringList keys, double factor = 1, double offset = 0) {
    for (QString &key : keys)
        key = Markers::normalizeUnit(key);
    keys.removeDuplicates();
    return {label, keys, factor, offset};
}

Range r(double low, double high) { return {low, high}; }

QStringList folded(const QStringList &aliases) {
    QStringList out;
    for (const QString &alias : aliases)
        out << Markers::foldText(alias).simplified();
    out.removeDuplicates();
    return out;
}

Marker count(const QString &id, Range typical, const QStringList &aliases) {
    Marker m;
    m.id = id;
    m.category = "blood";
    m.units = {unit("10⁹/L", CountKeys), unit("10³/µL", {"10^3/ul"}), unit("/µL", PerMicrolitre, 0.001)};
    m.si = 0;
    m.conventional = 1;
    m.any = m.female = m.male = typical;
    m.aliases = folded(aliases);
    return m;
}

Marker percent(const QString &id, Range typical, const QStringList &aliases) {
    Marker m;
    m.id = id;
    m.category = "blood";
    m.units = {unit("%", {"%"})};
    m.any = m.female = m.male = typical;
    m.aliases = folded(aliases);
    return m;
}

struct Builder {
    Marker m;
    Builder(const QString &id, const QString &category) {
        m.id = id;
        m.category = category;
    }
    Builder &units(QList<Unit> units, int si = 0, int conventional = 0) {
        m.units = std::move(units);
        m.si = si;
        m.conventional = conventional;
        return *this;
    }
    Builder &range(Range any) {
        m.any = m.female = m.male = any;
        return *this;
    }
    Builder &range(Range female, Range male) {
        m.female = female;
        m.male = male;
        // Any adult: the widest of the two.
        auto lower = [](double a, double b) { return std::isnan(a) || std::isnan(b) ? Open : std::min(a, b); };
        auto upper = [](double a, double b) { return std::isnan(a) || std::isnan(b) ? Open : std::max(a, b); };
        m.any = {lower(female.low, male.low), upper(female.high, male.high)};
        return *this;
    }
    Builder &aliases(const QStringList &aliases) {
        m.aliases = folded(aliases);
        return *this;
    }
    operator Marker() const { return m; }
};

// The typical adult ranges below are broad, common reference intervals; a
// lab's own range, printed on its report, always takes precedence.
QList<Marker> build() {
    QList<Marker> list;

    // Blood count.
    list << Builder("hemoglobin", "blood")
                .units({unit("g/L", GramsPerLitre), unit("g/dL", GramsPerDl, 10), unit("mmol/L", Millimolar, 16.11)}, 0, 1)
                .range(r(120, 160), r(135, 175))
                .aliases({"hemoglobin", "haemoglobin", "hgb", "hb", "hämoglobin", "haemoglobin (hb)", "hemoglobine",
                          "hemoglobina", "emoglobina", "hemoglobiini", "hemoglobina (hgb)", "гемоглобин",
                          "hemoglobin (hgb)", "hämoglobin (hb)", "hb (hämoglobin)"});
    list << Builder("hematocrit", "blood")
                .units({unit("%", {"%"}), unit("L/L", {"l/l"}, 100)}, 1, 0)
                .range(r(36, 46), r(41, 53))
                .aliases({"hematocrit", "haematocrit", "hct", "hkt", "hk", "hämatokrit", "hematocrite", "hématocrite",
                          "hematocrito", "ematocrito", "hematokrit", "hematókrito", "гематокрит", "pcv",
                          "packed cell volume"});
    list << Builder("rbc", "blood")
                .units({unit("10¹²/L", {"10^12/l", "/pl", "t/l", "tera/l", "x10^12/l"}),
                        unit("10⁶/µL", {"10^6/ul", "m/ul", "mil/ul", "million/ul", "10^6/mm3", "mill/mm3", "mio/ul",
                                         "10^6/mcl", "m/mm3", "milhões/mm³", "milhões/µL", "milh/mm³"})},
                       0, 1)
                .range(r(4.0, 5.2), r(4.5, 5.9))
                .aliases({"rbc", "red blood cells", "red blood cell count", "red cell count", "erythrocytes",
                          "erythrozyten", "ery", "erys", "érythrocytes", "erythrocytes (rbc)", "globules rouges", "hématies",
                          "hematies", "eritrocitos", "hematíes", "globulos rojos", "eritrociti", "globuli rossi",
                          "erytrocyty", "erytrocyten", "эритроциты", "rbc count", "erytrocyter", "rbcs", "rbcs count"});
    list << count("wbc", r(4.0, 11.0),
                  {"wbc", "wbcs", "white blood cells", "white blood cell count", "white cell count", "leukocytes", "leucocytes",
                   "leukozyten", "leuko", "leukos", "globules blancs", "leucocitos", "globulos blancos", "leucociti",
                   "globuli bianchi", "leukocyty", "leukocyten", "лейкоциты", "wbc count", "leukocyter", "tlc",
                   "total leukocyte count"});
    list << count("platelets", r(150, 400),
                  {"platelets", "platelet count", "plt", "thrombocytes", "thrombozyten", "thrombo", "thrombos",
                   "plaquettes", "plaquetas", "piastrine", "trombociti", "plaquetas (plt)", "płytki krwi", "trombocyty",
                   "trombocyten", "тромбоциты", "trombocyter", "plq"});
    list << Builder("mcv", "blood")
                .units({unit("fL", {"fl", "um3", "мкм3", "фл"})})
                .range(r(80, 100))
                .aliases({"mcv", "mean corpuscular volume", "mean cell volume", "vgm", "volume globulaire moyen", "vcm",
                          "volumen corpuscular medio", "volume corpuscolare medio", "mcv (mittleres zellvolumen)",
                          "mittleres zellvolumen", "средний объем эритроцита"});
    list << Builder("mch", "blood")
                .units({unit("pg", {"pg", "пг"}), unit("fmol", {"fmol"}, 16.11)})
                .range(r(27, 33))
                .aliases({"mch", "mean corpuscular hemoglobin", "mean cell haemoglobin", "mean cell hemoglobin", "tcmh",
                          "teneur corpusculaire moyenne en hemoglobine", "hcm", "hemoglobina corpuscular media",
                          "emoglobina corpuscolare media", "hbe", "mch (hbe)", "среднее содержание гемоглобина"});
    list << Builder("mchc", "blood")
                .units({unit("g/L", GramsPerLitre), unit("g/dL", GramsPerDl + QStringList{"%"}, 10),
                        unit("mmol/L", Millimolar, 16.11)},
                       0, 1)
                .range(r(320, 360))
                .aliases({"mchc", "mean corpuscular hemoglobin concentration", "mean cell haemoglobin concentration", "mean cell haemoglobin conc", "mean cell hemoglobin conc", "mean cell hb conc",
                          "ccmh", "chcm", "concentracion de hemoglobina corpuscular media", "mchc (mchc)",
                          "средняя концентрация гемоглобина"});
    list << Builder("rdw", "blood")
                .units({unit("%", {"%"})})
                .range(r(11.5, 14.5))
                .aliases({"rdw", "rdw-cv", "rdw cv", "red cell distribution width", "ide", "ery-dw", "edw",
                          "erythrozytenverteilungsbreite", "indice de distribution des globules rouges",
                          "amplitud de distribucion eritrocitaria", "ширина распределения эритроцитов"});
    list << Builder("mpv", "blood")
                .units({unit("fL", {"fl", "um3", "фл"})})
                .range(r(7.5, 12.5))
                .aliases({"mpv", "mean platelet volume", "vpm", "volume plaquettaire moyen", "volumen plaquetario medio",
                          "volume piastrinico medio", "mittleres thrombozytenvolumen", "средний объем тромбоцитов"});

    list << count("neutrophils", r(1.8, 7.5),
                  {"neutrophils", "neutrophil count", "absolute neutrophils", "neutrophils (absolute)", "neutrophils abs",
                   "neut", "neu", "anc", "neutrophile", "neutrophile granulozyten", "neutrophiles", "polynucleaires neutrophiles",
                   "neutrofilos", "neutrofili", "neutrofile", "neutrofielen", "нейтрофилы", "segs", "neut#", "neu#",
                   "neutrophils #"});
    list << percent("neutrophils_pct", r(40, 75),
                    {"neutrophils %", "neutrophil %", "neut%", "neu%", "neutrophils (%)", "neutrophile %",
                     "neutrofilos %", "neutrofili %"});
    list << count("lymphocytes", r(1.0, 4.0),
                  {"lymphocytes", "lymphocyte count", "absolute lymphocytes", "lymphocytes (absolute)", "lymphs", "lym", "lymp",
                   "lymph", "lymphozyten", "lymphocytes", "linfocitos", "linfociti", "limfocyty", "lymfocyten",
                   "лимфоциты", "lym#", "lymph#", "lymphocytes #"});
    list << percent("lymphocytes_pct", r(20, 45),
                    {"lymphocytes %", "lymphocyte %", "lym%", "lymph%", "lymphocytes (%)", "lymphozyten %",
                     "linfocitos %", "linfociti %"});
    list << count("monocytes", r(0.2, 1.0),
                  {"monocytes", "monocyte count", "absolute monocytes", "monocytes (absolute)", "mono", "mon", "monos",
                   "monozyten", "monocitos", "monociti", "monocyty", "monocyten", "моноциты", "mon#", "mono#"});
    list << percent("monocytes_pct", r(2, 10),
                    {"monocytes %", "monocyte %", "mon%", "mono%", "monocytes (%)", "monozyten %", "monocitos %"});
    list << count("eosinophils", r(0.0, 0.5),
                  {"eosinophils", "eosinophil count", "absolute eosinophils", "eosinophils (absolute)", "eos", "eosin", "eo#",
                   "eosinophile", "eosinophile granulozyten", "eosinophiles", "polynucleaires eosinophiles", "eosinofilos",
                   "eosinofili", "eozynofile", "eosinofielen", "эозинофилы", "eos#"});
    list << percent("eosinophils_pct", r(0, 6),
                    {"eosinophils %", "eosinophil %", "eos%", "eo%", "eosinophils (%)", "eosinophile %", "eosinofilos %"});
    list << count("basophils", r(0.0, 0.1),
                  {"basophils", "basophil count", "absolute basophils", "basophils (absolute)", "baso", "bas", "basos",
                   "basophile", "basophile granulozyten", "basophiles", "polynucleaires basophiles", "basofilos",
                   "basofili", "bazofile", "basofielen", "базофилы", "baso#", "bas#"});
    list << percent("basophils_pct", r(0, 2),
                    {"basophils %", "basophil %", "baso%", "bas%", "basophils (%)", "basophile %", "basofilos %"});

    // Blood sugar.
    list << Builder("glucose", "sugar")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 1 / 18.016), unit("g/L", GramsPerLitre, 5.551)}, 0, 1)
                .range(r(3.9, 5.6))
                .aliases({"glucose", "fasting glucose", "glucose, fasting", "glucose (fasting)", "blood glucose",
                          "fasting blood sugar", "fbs", "blood sugar", "glu", "glukose", "nüchternglukose", "glucose a jeun",
                          "glycemie", "glycémie à jeun", "glucosa", "glucemia", "glicemia", "glucose sérique", "glukoza",
                          "glucose (nuchter)", "глюкоза", "fasting plasma glucose", "fpg", "plasma glucose"});
    list << Builder("hba1c", "sugar")
                .units({unit("%", {"%", "% hb", "%hb"}), unit("mmol/mol", {"mmol/mol", "ммоль/моль"}, 0.09148, 2.152)}, 1, 0)
                .range(r(4.0, 5.6))
                .aliases({"hba1c", "hb a1c", "a1c", "hemoglobin a1c", "haemoglobin a1c", "glycated hemoglobin",
                          "glycated haemoglobin", "glycosylated hemoglobin", "hba1c (ngsp)", "hba1c (ifcc)", "hämoglobin a1c",
                          "glykiertes hämoglobin", "hemoglobine glyquee", "hémoglobine glyquée", "hemoglobina glicosilada",
                          "hemoglobina glicada", "emoglobina glicata", "hemoglobina glikowana", "гликированный гемоглобин",
                          "glycohemoglobin"});

    // Kidneys.
    list << Builder("creatinine", "kidney")
                .units({unit("µmol/L", Micromolar), unit("mg/dL", MgDl, 88.42), unit("mg/L", {"mg/l"}, 8.842)}, 0, 1)
                .range(r(45, 90), r(60, 110))
                .aliases({"creatinine", "creatinine, serum", "serum creatinine", "creat", "crea", "cre", "kreatinin",
                          "créatinine", "créatininémie", "creatinina", "creatinina sierica", "kreatynina", "creatinine (serum)",
                          "креатинин"});
    list << Builder("urea", "kidney")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.1665), unit("g/L", GramsPerLitre, 16.65)}, 0, 1)
                .range(r(2.5, 7.8))
                .aliases({"urea", "serum urea", "harnstoff", "urée", "urée sanguine", "uree", "urea sérica", "ureia",
                          "azotemia", "mocznik", "ureum", "мочевина", "urea (serum)"});
    list << Builder("bun", "kidney")
                .units({unit("mg/dL", MgDl), unit("mmol/L", Millimolar, 2.801)}, 1, 0)
                .range(r(7, 20))
                .aliases({"bun", "blood urea nitrogen", "urea nitrogen", "urea nitrogen (bun)", "harnstoff-stickstoff",
                          "nitrogeno ureico", "nitrógeno ureico en sangre", "azote uréique"});
    list << Builder("egfr", "kidney")
                .units({unit("mL/min/1.73 m²", {"ml/min/1.73m2", "ml/min/1.73m^2", "ml/min/1.73", "ml/min", "ml/min/1,73m2",
                                                "ml/min/1.73qm", "ml/min/1,73", "ml/min/1.73 m2", "мл/мин/1,73м2"})})
                .range(r(60, Open))
                .aliases({"egfr", "estimated gfr", "gfr", "gfr, estimated", "egfr (ckd-epi)", "ckd-epi", "gfr (ckd-epi)",
                          "estimated glomerular filtration rate", "dfg", "debit de filtration glomerulaire", "tfg",
                          "filtrado glomerular", "filtrado glomerular estimado", "vfg", "egfr (mdrd)", "скф"});
    list << Builder("uric_acid", "kidney")
                .units({unit("µmol/L", Micromolar), unit("mg/dL", MgDl, 59.48), unit("mmol/L", Millimolar, 1000)}, 0, 1)
                .range(r(150, 360), r(200, 420))
                .aliases({"uric acid", "urate", "harnsäure", "acide urique", "uricemie", "acido urico", "ácido úrico",
                          "uricemia", "kwas moczowy", "urinezuur", "мочевая кислота"});

    // Salts and minerals.
    list << Builder("sodium", "electrolytes")
                .units({unit("mmol/L", Millimolar + QStringList{"meq/l"})})
                .range(r(135, 145))
                .aliases({"sodium", "na", "na+", "natrium", "sodio", "sódio", "sod", "sodium (na)", "natremie", "sód",
                          "натрий"});
    list << Builder("potassium", "electrolytes")
                .units({unit("mmol/L", Millimolar + QStringList{"meq/l"})})
                .range(r(3.5, 5.1))
                .aliases({"potassium", "k", "k+", "kalium", "potasio", "potássio", "potassio", "pot", "potassium (k)",
                          "kaliemie", "potas", "калий"});
    list << Builder("chloride", "electrolytes")
                .units({unit("mmol/L", Millimolar + QStringList{"meq/l"})})
                .range(r(98, 107))
                .aliases({"chloride", "cl", "cl-", "chlorid", "chlorure", "chlorures", "cloro", "cloruro", "chlorki",
                          "хлор", "хлориды", "chloride (cl)"});
    list << Builder("bicarbonate", "electrolytes")
                .units({unit("mmol/L", Millimolar + QStringList{"meq/l"})})
                .range(r(22, 29))
                .aliases({"bicarbonate", "hco3", "hco3-", "co2", "total co2", "carbon dioxide", "co2, total", "bicarbonat",
                          "bicarbonates", "bicarbonato", "standardbicarbonat", "бикарбонат"});
    list << Builder("calcium", "electrolytes")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.2495), unit("mEq/L", {"meq/l"}, 0.5)}, 0, 1)
                .range(r(2.15, 2.55))
                .aliases({"calcium", "ca", "ca++", "ca2+", "total calcium", "calcium, total", "kalzium", "calcemie",
                          "calcio", "calcio total", "wapń", "kalk", "кальций", "кальций общий"});
    list << Builder("magnesium", "electrolytes")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.4114), unit("mEq/L", {"meq/l"}, 0.5)}, 0, 1)
                .range(r(0.70, 1.00))
                .aliases({"magnesium", "mg", "mg++", "magnésium", "magnesemie", "magnesio", "magnez", "магний"});
    list << Builder("phosphate", "electrolytes")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.3229)}, 0, 1)
                .range(r(0.80, 1.45))
                .aliases({"phosphate", "phosphorus", "phos", "inorganic phosphate", "phosphat", "anorganisches phosphat",
                          "phosphore", "phosphoremie", "fosforo", "fósforo", "fosfato", "fosfor", "фосфор"});

    // Liver.
    list << Builder("alt", "liver")
                .units({unit("U/L", UnitsPerLitre), unit("µkat/L", {"ukat/l"}, 60)})
                .range(r(7, 55))
                .aliases({"alt", "alt (sgpt)", "sgpt", "gpt", "alat", "alanine aminotransferase", "alanine transaminase",
                          "alt/gpt", "gpt (alt)", "alanin-aminotransferase", "alat (sgpt)", "transaminase gpt",
                          "alanina aminotransferasa", "tgp", "alanina aminotransferasi", "алт", "аланинаминотрансфераза"});
    list << Builder("ast", "liver")
                .units({unit("U/L", UnitsPerLitre), unit("µkat/L", {"ukat/l"}, 60)})
                .range(r(10, 40))
                .aliases({"ast", "ast (sgot)", "sgot", "got", "asat", "aspartate aminotransferase", "aspartate transaminase",
                          "ast/got", "got (ast)", "aspartat-aminotransferase", "asat (sgot)", "transaminase got",
                          "aspartato aminotransferasa", "tgo", "aspartato aminotransferasi", "аст",
                          "аспартатаминотрансфераза"});
    list << Builder("alp", "liver")
                .units({unit("U/L", UnitsPerLitre), unit("µkat/L", {"ukat/l"}, 60)})
                .range(r(40, 130))
                .aliases({"alp", "alkaline phosphatase", "alk phos", "alk. phosphatase", "ap", "alkalische phosphatase",
                          "phosphatases alcalines", "pal", "fosfatasa alcalina", "fa", "fosfatasi alcalina", "falk",
                          "fosfataza alkaliczna", "щелочная фосфатаза"});
    list << Builder("ggt", "liver")
                .units({unit("U/L", UnitsPerLitre), unit("µkat/L", {"ukat/l"}, 60)})
                .range(r(5, 40), r(10, 60))
                .aliases({"ggt", "gamma gt", "gamma-gt", "γ-gt", "gamma-glutamyltransferase", "gamma glutamyl transferase",
                          "ggtp", "gamma-glutamyl transferase", "g-gt", "γgt", "gamma glutamil transferasa",
                          "gamma-glutamiltransferasi", "гамма-гт", "ггт"});
    list << Builder("bilirubin", "liver")
                .units({unit("µmol/L", Micromolar), unit("mg/dL", MgDl, 17.1), unit("mg/L", {"mg/l"}, 1.71)}, 0, 1)
                .range(r(3, 21))
                .aliases({"bilirubin", "total bilirubin", "bilirubin, total", "bilirubin total", "t. bili", "tbil",
                          "t-bil", "gesamtbilirubin", "bilirubin gesamt", "bilirubine totale", "bilirubine", "bilirrubina total",
                          "bilirrubina", "bilirubina totale", "bilirubina", "bilirubina całkowita", "билирубин общий",
                          "билирубин"});
    list << Builder("bilirubin_direct", "liver")
                .units({unit("µmol/L", Micromolar), unit("mg/dL", MgDl, 17.1), unit("mg/L", {"mg/l"}, 1.71)}, 0, 1)
                .range(r(0, 5))
                .aliases({"direct bilirubin", "bilirubin, direct", "bilirubin direct", "conjugated bilirubin", "d. bili",
                          "dbil", "d-bil", "direktes bilirubin", "bilirubin direkt", "bilirubine conjuguée",
                          "bilirubine directe", "bilirrubina directa", "bilirubina diretta", "билирубин прямой"});
    list << Builder("ldh", "liver")
                .units({unit("U/L", UnitsPerLitre), unit("µkat/L", {"ukat/l"}, 60)})
                .range(r(140, 280))
                .aliases({"ldh", "ld", "lactate dehydrogenase", "lactic dehydrogenase", "laktatdehydrogenase",
                          "lactate deshydrogenase", "lacticodeshydrogenase", "ldh (lactato deshidrogenasa)",
                          "lattato deidrogenasi", "лдг"});
    list << Builder("total_protein", "liver")
                .units({unit("g/L", GramsPerLitre), unit("g/dL", GramsPerDl, 10)}, 0, 1)
                .range(r(60, 80))
                .aliases({"total protein", "protein, total", "protein total", "gesamteiweiß", "gesamteiweiss",
                          "gesamtprotein", "proteines totales", "protides totaux", "proteinas totales", "proteine totali",
                          "białko całkowite", "totaal eiwit", "общий белок"});
    list << Builder("albumin", "liver")
                .units({unit("g/L", GramsPerLitre), unit("g/dL", GramsPerDl, 10)}, 0, 1)
                .range(r(35, 50))
                .aliases({"albumin", "alb", "albumine", "albúmina", "albumina", "albuminemie", "альбумин", "albumin, serum"});

    // Fats.
    list << Builder("cholesterol", "lipids")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.02586), unit("g/L", GramsPerLitre, 2.586)}, 0, 1)
                .range(r(Open, 5.2))
                .aliases({"cholesterol", "total cholesterol", "cholesterol, total", "cholesterol total", "chol",
                          "gesamtcholesterin", "cholesterin", "cholesterin gesamt", "cholesterol total", "cholesterol totale",
                          "colesterol", "colesterol total", "colesterolo totale", "colesterolo", "cholesterol całkowity",
                          "холестерин", "холестерин общий", "tc"});
    list << Builder("ldl", "lipids")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.02586), unit("g/L", GramsPerLitre, 2.586)}, 0, 1)
                .range(r(Open, 3.0))
                .aliases({"ldl", "ldl cholesterol", "ldl-c", "ldl-cholesterol", "ldl cholesterol (calc)", "ldl calc",
                          "ldl-cholesterin", "cholesterol ldl", "ldl-colesterol", "colesterol ldl", "colesterolo ldl",
                          "cholesterol-ldl", "лпнп", "холестерин лпнп", "ldl direct"});
    list << Builder("hdl", "lipids")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.02586), unit("g/L", GramsPerLitre, 2.586)}, 0, 1)
                .range(r(1.3, Open), r(1.0, Open))
                .aliases({"hdl", "hdl cholesterol", "hdl-c", "hdl-cholesterol", "hdl-cholesterin", "cholesterol hdl",
                          "hdl-colesterol", "colesterol hdl", "colesterolo hdl", "cholesterol-hdl", "лпвп",
                          "холестерин лпвп"});
    list << Builder("triglycerides", "lipids")
                .units({unit("mmol/L", Millimolar), unit("mg/dL", MgDl, 0.01129), unit("g/L", GramsPerLitre, 1.129)}, 0, 1)
                .range(r(Open, 1.7))
                .aliases({"triglycerides", "triglyceride", "trig", "trigs", "tg", "triglyceride (tg)", "triglyzeride",
                          "triglycérides", "trigliceridos", "triglicéridos", "trigliceridi", "triglicerydy", "triglyceriden",
                          "триглицериды"});

    // Thyroid.
    list << Builder("tsh", "thyroid")
                .units({unit("mIU/L", {"miu/l", "uiu/ml", "mu/l", "mui/l", "uui/ml", "uu/ml", "мме/л", "мкме/мл"})})
                .range(r(0.4, 4.0))
                .aliases({"tsh", "thyroid stimulating hormone", "thyrotropin", "tsh basal", "tsh, 3rd generation",
                          "tsh ultrasensible", "tsh us", "thyreotropin", "tirotropina", "ттг", "тиреотропный гормон",
                          "tsh (thyrotropin)"});
    list << Builder("ft4", "thyroid")
                .units({unit("pmol/L", {"pmol/l", "пмоль/л"}), unit("ng/dL", {"ng/dl"}, 12.87), unit("ng/L", {"ng/l"}, 1.287)}, 0, 1)
                .range(r(12, 22))
                .aliases({"free t4", "ft4", "t4, free", "t4 free", "free thyroxine", "thyroxine, free", "freies t4",
                          "ft4 (freies thyroxin)", "t4 libre", "t4l", "tiroxina libre", "t4 libera", "ft4 (tiroxina libera)",
                          "св. т4", "т4 свободный"});
    list << Builder("ft3", "thyroid")
                .units({unit("pmol/L", {"pmol/l", "пмоль/л"}), unit("pg/mL", {"pg/ml", "ng/l"}, 1.536)}, 0, 1)
                .range(r(3.1, 6.8))
                .aliases({"free t3", "ft3", "t3, free", "t3 free", "free triiodothyronine", "triiodothyronine, free",
                          "freies t3", "t3 libre", "t3l", "triyodotironina libre", "t3 libera", "св. т3",
                          "т3 свободный"});

    // Iron.
    list << Builder("ferritin", "iron")
                .units({unit("µg/L", {"ug/l", "ng/ml", "мкг/л", "нг/мл"}), unit("pmol/L", {"pmol/l"}, 0.445)})
                .range(r(15, 150), r(30, 400))
                .aliases({"ferritin", "ferritine", "ferritina", "ferrytyna", "ферритин", "serum ferritin", "ferritin, serum"});
    list << Builder("iron", "iron")
                .units({unit("µmol/L", Micromolar), unit("µg/dL", {"ug/dl", "mcg/dl"}, 0.1791), unit("µg/L", {"ug/l"}, 0.01791)}, 0, 1)
                .range(r(10, 30))
                .aliases({"iron", "serum iron", "iron, serum", "fe", "eisen", "fer", "fer serique", "hierro", "hierro sérico",
                          "ferro", "sideremia", "żelazo", "ijzer", "железо", "железо сывороточное"});
    list << Builder("transferrin", "iron")
                .units({unit("g/L", GramsPerLitre), unit("mg/dL", MgDl, 0.01)}, 0, 1)
                .range(r(2.0, 3.6))
                .aliases({"transferrin", "transferrine", "transferrina", "transferyna", "трансферрин"});
    list << Builder("transferrin_saturation", "iron")
                .units({unit("%", {"%"})})
                .range(r(20, 50))
                .aliases({"transferrin saturation", "tsat", "iron saturation", "% saturation", "transferrinsättigung",
                          "coefficient de saturation de la transferrine", "cst", "saturacion de transferrina",
                          "saturación de transferrina", "saturazione della transferrina", "насыщение трансферрина"});
    list << Builder("tibc", "iron")
                .units({unit("µmol/L", Micromolar), unit("µg/dL", {"ug/dl", "mcg/dl"}, 0.1791)}, 0, 1)
                .range(r(45, 80))
                .aliases({"tibc", "total iron binding capacity", "iron binding capacity", "iron bind.cap.", "iron bind. cap.", "iron bind cap", "totale eisenbindungskapazität",
                          "capacite totale de fixation", "capacidad total de fijacion de hierro", "ожсс"});

    // Vitamins.
    list << Builder("b12", "vitamins")
                .units({unit("pmol/L", {"pmol/l", "пмоль/л"}), unit("pg/mL", {"pg/ml", "ng/l", "пг/мл"}, 0.738)}, 0, 1)
                .range(r(150, 700))
                .aliases({"vitamin b12", "b12", "vit b12", "vitamin b-12", "cobalamin", "cyanocobalamin", "holotranscobalamin",
                          "vitamine b12", "vitamina b12", "witamina b12", "витамин b12", "витамин в12"});
    list << Builder("folate", "vitamins")
                .units({unit("nmol/L", {"nmol/l", "нмоль/л"}), unit("ng/mL", {"ng/ml", "ug/l"}, 2.266)}, 0, 1)
                .range(r(7, 45))
                .aliases({"folate", "folic acid", "serum folate", "folsäure", "folat", "folates", "acide folique",
                          "folatos", "acido folico", "ácido fólico", "folati", "kwas foliowy", "фолиевая кислота",
                          "vitamin b9"});
    list << Builder("vitamin_d", "vitamins")
                .units({unit("nmol/L", {"nmol/l", "нмоль/л"}), unit("ng/mL", {"ng/ml", "ug/l", "нг/мл"}, 2.496)}, 0, 1)
                .range(r(50, 250))
                .aliases({"vitamin d", "25-oh vitamin d", "25-hydroxyvitamin d", "25(oh)d", "25-oh-d", "vitamin d, 25-hydroxy",
                          "25-hydroxy vitamin d", "vitamin d3", "25-oh-vitamin d3", "vitamin d (25-oh)", "calcidiol",
                          "25-oh-vitamin-d", "vitamin d 25-oh", "vitamine d", "25-oh vitamine d", "vitamina d",
                          "25-oh vitamina d", "witamina d", "витамин d", "витамин д", "25-oh витамин d", "vit d"});

    // Inflammation.
    list << Builder("crp", "inflammation")
                .units({unit("mg/L", {"mg/l", "мг/л"}), unit("mg/dL", MgDl, 10)}, 0, 0)
                .range(r(Open, 5))
                .aliases({"crp", "c-reactive protein", "c reactive protein", "hs-crp", "hscrp", "crp (hs)",
                          "c-reaktives protein", "proteine c reactive", "pcr", "proteina c reactiva", "proteína c reativa",
                          "proteina c reattiva", "białko c-reaktywne", "срб", "с-реактивный белок", "crp, high sensitivity"});
    list << Builder("esr", "inflammation")
                .units({unit("mm/h", {"mm/h", "mm/hr", "mm/1h", "mm/1st hr", "mm/1. std", "mm/std", "мм/ч", "mm/1ª hora", "mm/1a hora", "mm/hora", "mm/1 hora"})})
                .range(r(0, 20), r(0, 15))
                .aliases({"esr", "sed rate", "erythrocyte sedimentation rate", "sedimentation rate", "bsg", "bks",
                          "blutsenkung", "blutkörperchensenkungsgeschwindigkeit", "vs", "vitesse de sedimentation", "vsg", "v.s.g.", "e.s.r.", "v.s.g",
                          "velocidad de sedimentacion", "ob", "соэ"});

    // Clotting.
    list << Builder("inr", "clotting")
                .units({unit("", {"", "inr", "ratio"})})
                .range(r(0.8, 1.2))
                .aliases({"inr", "pt inr", "pt/inr", "inr (pt)", "prothrombin time inr", "quick inr", "inr-ratio", "мно"});

    return list;
}

QList<Marker> &mutableAll() {
    static QList<Marker> list = build();
    return list;
}

QMutex &aliasLock() {
    static QMutex lock;
    return lock;
}

} // namespace

int Marker::unitIndex(const QString &normalizedKey) const {
    for (int i = 0; i < units.size(); ++i)
        if (units[i].keys.contains(normalizedKey))
            return i;
    return -1;
}

namespace Markers {

const QList<Marker> &all() {
    // The alias catalogs compiled into the binary are added once, before
    // anything reads the list.
    static const bool loaded = [] {
        loadAliasDirectory(":/aliases");
        return true;
    }();
    Q_UNUSED(loaded);
    return mutableAll();
}

const Marker *find(const QString &id) {
    for (const Marker &marker : all())
        if (marker.id == id)
            return &marker;
    return nullptr;
}

const QStringList &categories() {
    static const QStringList list{"blood", "sugar", "kidney", "electrolytes", "liver", "lipids",
                                  "thyroid", "iron", "vitamins", "inflammation", "clotting"};
    return list;
}

QString foldText(const QString &text) {
    QString out;
    out.reserve(text.size());
    for (const QChar c : text) {
        QChar f = c;
        const QChar::Script script = c.script();
        if (c.unicode() >= 0x80
            && (script == QChar::Script_Latin || script == QChar::Script_Greek || script == QChar::Script_Cyrillic)) {
            // The base letter of an accented one: é to e, ü to u, й to и.
            // Only where the rest are accents: a Hangul syllable decomposes
            // into letters, and Japanese voicing marks change the word.
            const QString decomposed = QString(c).normalized(QString::NormalizationForm_D);
            bool accents = decomposed.size() > 1;
            for (qsizetype i = 1; i < decomposed.size(); ++i)
                accents = accents && decomposed[i].isMark();
            if (accents)
                f = decomposed.at(0);
            if (c == QChar(0x00DF)) // ß keeps its place as one character
                f = 's';
        }
        out += f.toLower();
    }
    return out;
}

QString normalizeUnit(const QString &unit) {
    QString s = unit.toLower();
    static const QHash<QChar, QChar> superscripts{
        {QChar(0x2070), '0'}, {QChar(0x00B9), '1'}, {QChar(0x00B2), '2'}, {QChar(0x00B3), '3'},
        {QChar(0x2074), '4'}, {QChar(0x2075), '5'}, {QChar(0x2076), '6'}, {QChar(0x2077), '7'},
        {QChar(0x2078), '8'}, {QChar(0x2079), '9'}};
    QString out;
    for (QChar c : s) {
        if (c.isSpace())
            continue;
        if (c == QChar(0x00B5) || c == QChar(0x03BC)) // micro sign, Greek mu
            c = 'u';
        else if (c == QChar(0x00D7)) // ×
            c = 'x';
        else if (c == QChar(0x2044) || c == QChar(0x2215)) // fraction and division slashes
            c = '/';
        if (const auto it = superscripts.constFind(c); it != superscripts.constEnd()) {
            // 10³ is a power of ten; mm³ and m² are cubic and square.
            if (!out.endsWith('^') && !(!out.isEmpty() && out.back().isLetter()))
                out += '^';
            c = *it;
        }
        out += c;
    }
    out.replace("mcg", "ug").replace("mcmol", "umol");
    // Powers of ten: 10E9, 10*9, 10**9, and 10^9 agree; a leading x goes.
    static const QRegularExpression power("10(?:\\*\\*|\\*|e|\\^)(\\d+)");
    out.replace(power, "10^\\1");
    if (out.startsWith("x10^"))
        out.remove(0, 1);
    out.replace("/liter", "/l").replace("/litre", "/l");
    out.replace("cmm", "mm3");
    return out;
}

void addAliases(const QString &markerId, const QStringList &aliases) {
    QMutexLocker locker(&aliasLock());
    for (Marker &marker : mutableAll()) {
        if (marker.id != markerId)
            continue;
        for (const QString &alias : aliases) {
            const QString f = foldText(alias).simplified();
            if (!f.isEmpty() && !marker.aliases.contains(f))
                marker.aliases << f;
        }
    }
}

void loadAliasDirectory(const QString &directory) {
    for (const QFileInfo &info : QDir(directory).entryInfoList({"*.json"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
        for (auto it = object.begin(); it != object.end(); ++it) {
            QStringList names;
            for (const QJsonValue &v : it.value().toArray())
                names << v.toString();
            addAliases(it.key(), names);
        }
    }
}

} // namespace Markers
