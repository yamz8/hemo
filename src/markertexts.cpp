#include "markers.h"

// What each test is, and what a high or low result commonly goes with, in
// plain words. These are general explanations, never a diagnosis: the window
// says so, and points the reader to their doctor.

QString MarkerTexts::category(const QString &id) {
    if (id == "blood") return tr("Blood count");
    if (id == "sugar") return tr("Blood sugar");
    if (id == "kidney") return tr("Kidneys");
    if (id == "electrolytes") return tr("Salts and minerals");
    if (id == "liver") return tr("Liver and proteins");
    if (id == "lipids") return tr("Cholesterol and fats");
    if (id == "thyroid") return tr("Thyroid");
    if (id == "iron") return tr("Iron");
    if (id == "vitamins") return tr("Vitamins");
    if (id == "inflammation") return tr("Inflammation");
    if (id == "clotting") return tr("Clotting");
    return id;
}

MarkerTexts::Text MarkerTexts::text(const QString &id) {
    // Blood count.
    if (id == "hemoglobin")
        return {tr("Hemoglobin"),
                tr("The protein in red blood cells that carries oxygen from the lungs to the rest of the body."),
                tr("Can be high with dehydration, smoking, living at high altitude, or conditions that make the body produce more red cells."),
                tr("A low value is called anemia. Common causes are low iron, blood loss, heavy periods, or a lack of vitamin B12 or folate.")};
    if (id == "hematocrit")
        return {tr("Hematocrit"),
                tr("The share of your blood's volume taken up by red blood cells."),
                tr("Often high with dehydration, smoking, or high altitude; it usually moves together with hemoglobin."),
                tr("Usually low together with hemoglobin, in anemia or after blood loss.")};
    if (id == "rbc")
        return {tr("Red blood cells"),
                tr("How many red blood cells, which carry oxygen, are in a volume of blood."),
                tr("Can be high with dehydration, smoking, high altitude, or some heart, lung, or bone marrow conditions."),
                tr("Can be low with anemia, blood loss, or a lack of iron, vitamin B12, or folate.")};
    if (id == "wbc")
        return {tr("White blood cells"),
                tr("The cells of the immune system, which fight infection."),
                tr("Often high during an infection or inflammation, after hard exercise or stress, or with some medicines such as steroids."),
                tr("Can be low after a viral infection, with some medicines, or with conditions affecting the bone marrow or immune system.")};
    if (id == "platelets")
        return {tr("Platelets"),
                tr("Small cell fragments that help blood clot and stop bleeding."),
                tr("Can be high during inflammation or infection, with low iron, after surgery, or with some bone marrow conditions."),
                tr("Can be low after a viral infection, with some medicines, heavy alcohol use, or liver or immune conditions. Very low values raise the risk of bleeding.")};
    if (id == "mcv")
        return {tr("Mean cell volume (MCV)"),
                tr("The average size of your red blood cells. It helps tell different kinds of anemia apart."),
                tr("Large red cells are seen with a lack of vitamin B12 or folate, heavy alcohol use, liver conditions, or some medicines."),
                tr("Small red cells are most often due to low iron, and sometimes to inherited conditions such as thalassemia trait.")};
    if (id == "mch")
        return {tr("Mean cell hemoglobin (MCH)"),
                tr("The average amount of hemoglobin in each red blood cell."),
                tr("Usually high together with a high MCV, as with a lack of vitamin B12 or folate."),
                tr("Usually low together with a low MCV, most often from low iron.")};
    if (id == "mchc")
        return {tr("Mean cell hemoglobin concentration (MCHC)"),
                tr("How concentrated hemoglobin is inside the red blood cells."),
                tr("Is uncommon; it can come with some inherited red cell conditions, or be an artifact of the sample."),
                tr("Is most often seen with low iron.")};
    if (id == "rdw")
        return {tr("Red cell distribution width (RDW)"),
                tr("How much your red blood cells vary in size."),
                tr("Means the red cells vary a lot in size, as is common early in iron, vitamin B12, or folate deficiency."),
                tr("A low value is not a concern on its own.")};
    if (id == "mpv")
        return {tr("Mean platelet volume (MPV)"),
                tr("The average size of your platelets. Young platelets are larger."),
                tr("Often means the body is making new platelets quickly, for example after platelets were used up."),
                tr("Can be seen when the bone marrow makes fewer platelets. On its own it rarely means much.")};
    if (id == "neutrophils" || id == "neutrophils_pct")
        return {id == "neutrophils" ? tr("Neutrophils") : tr("Neutrophils (%)"),
                tr("The most common white blood cells, the first to respond to bacterial infections."),
                tr("Often high with a bacterial infection, inflammation, stress, smoking, or steroid medicines."),
                tr("Can be low after a viral infection, with some medicines, or in some people of African or Middle Eastern descent without any illness. Very low values raise the risk of infection.")};
    if (id == "lymphocytes" || id == "lymphocytes_pct")
        return {id == "lymphocytes" ? tr("Lymphocytes") : tr("Lymphocytes (%)"),
                tr("White blood cells that fight viruses and make antibodies."),
                tr("Often high during or after a viral infection, and sometimes with conditions of the immune system or blood."),
                tr("Can be low during an acute illness, with stress or steroid medicines, or with conditions affecting the immune system.")};
    if (id == "monocytes" || id == "monocytes_pct")
        return {id == "monocytes" ? tr("Monocytes") : tr("Monocytes (%)"),
                tr("White blood cells that clear away germs and dead cells."),
                tr("Can be high while recovering from an infection, or with long-lasting infections or inflammation."),
                tr("A low value is rarely a concern on its own.")};
    if (id == "eosinophils" || id == "eosinophils_pct")
        return {id == "eosinophils" ? tr("Eosinophils") : tr("Eosinophils (%)"),
                tr("White blood cells involved in allergies and in fighting parasites."),
                tr("Often high with allergies, asthma, eczema, some medicines, or parasitic infections."),
                tr("A low value is not a concern on its own.")};
    if (id == "basophils" || id == "basophils_pct")
        return {id == "basophils" ? tr("Basophils") : tr("Basophils (%)"),
                tr("The rarest white blood cells, involved in allergic reactions."),
                tr("A slightly high value can come with allergies or inflammation; a clearly high one is worth discussing with a doctor."),
                tr("A low value is not a concern on its own.")};

    // Blood sugar.
    if (id == "glucose")
        return {tr("Glucose"),
                tr("The sugar in your blood, the body's main fuel. The usual range is for a sample taken after not eating for at least 8 hours."),
                tr("Can be high if you ate before the test, with stress or steroid medicines, or with prediabetes or diabetes."),
                tr("Can be low after a long fast or hard exercise, or with some diabetes medicines.")};
    if (id == "hba1c")
        return {tr("HbA1c"),
                tr("Your average blood sugar over the past two to three months, measured from sugar attached to hemoglobin."),
                tr("A high value means blood sugar has been high on average. 5.7–6.4% (39–47 mmol/mol) is usually called prediabetes, and 6.5% (48 mmol/mol) or more suggests diabetes."),
                tr("Can read low after blood loss or with conditions that shorten the life of red blood cells.")};

    // Kidneys.
    if (id == "creatinine")
        return {tr("Creatinine"),
                tr("A waste product from muscles that the kidneys filter out. It shows how well the kidneys are working."),
                tr("Can be high with reduced kidney function, dehydration, a lot of muscle, a meal high in meat, or some medicines."),
                tr("Usually reflects having less muscle, and is rarely a concern.")};
    if (id == "urea")
        return {tr("Urea"),
                tr("A waste product made when the body breaks down protein, filtered out by the kidneys."),
                tr("Can be high with dehydration, a high-protein diet, reduced kidney function, or bleeding in the stomach or gut."),
                tr("Can be low with a low-protein diet, during pregnancy, or with liver conditions.")};
    if (id == "bun")
        return {tr("Blood urea nitrogen (BUN)"),
                tr("The nitrogen in urea, a waste product of protein that the kidneys filter out."),
                tr("Can be high with dehydration, a high-protein diet, reduced kidney function, or bleeding in the stomach or gut."),
                tr("Can be low with a low-protein diet, during pregnancy, or with liver conditions.")};
    if (id == "egfr")
        return {tr("eGFR"),
                tr("An estimate of how much blood your kidneys filter each minute, worked out from creatinine, age, and sex."),
                tr("A high value is not a concern."),
                tr("Below 60 for three months or more suggests chronic kidney disease. Between 60 and 90 is common in older adults and is not a problem on its own.")};
    if (id == "uric_acid")
        return {tr("Uric acid"),
                tr("A waste product from breaking down purines, found in meat, seafood, and alcohol."),
                tr("Can be high with a diet rich in meat, seafood, alcohol, or sugary drinks, with reduced kidney function, or with some medicines. High levels can cause gout or kidney stones."),
                tr("A low value is rarely a concern.")};

    // Salts and minerals.
    if (id == "sodium")
        return {tr("Sodium"),
                tr("A salt that controls the balance of water in the body and helps nerves and muscles work."),
                tr("Is most often due to not drinking enough water or losing water."),
                tr("Can come with drinking a great deal of water, some medicines (such as water pills), vomiting or diarrhea, or heart, liver, or kidney conditions.")};
    if (id == "potassium")
        return {tr("Potassium"),
                tr("A salt that keeps nerves, muscles, and the heart beating normally."),
                tr("Can be high with reduced kidney function or some medicines. It also reads falsely high when the sample was handled roughly or left too long before testing."),
                tr("Can be low with vomiting, diarrhea, or water pills.")};
    if (id == "chloride")
        return {tr("Chloride"),
                tr("A salt that works with sodium to balance water and acids in the body."),
                tr("Usually comes with dehydration or with changes in the body's acid balance."),
                tr("Usually comes with vomiting, or with low sodium.")};
    if (id == "bicarbonate")
        return {tr("Bicarbonate"),
                tr("Shows the balance of acid in your blood."),
                tr("Can be high with vomiting, dehydration, water pills, or some lung conditions."),
                tr("Can be low with diarrhea, kidney conditions, or when the body makes too much acid, as in uncontrolled diabetes.")};
    if (id == "calcium")
        return {tr("Calcium"),
                tr("A mineral for bones and teeth that also helps nerves, muscles, and the heart work."),
                tr("Can come with an overactive parathyroid gland, a lot of vitamin D or calcium supplements, or some other conditions; worth discussing with a doctor."),
                tr("Is often due to low albumin, which carries calcium in the blood, or to low vitamin D or magnesium.")};
    if (id == "magnesium")
        return {tr("Magnesium"),
                tr("A mineral that muscles, nerves, and the heart need to work properly."),
                tr("Is uncommon; it can come with reduced kidney function or a lot of magnesium supplements or antacids."),
                tr("Can come with diarrhea, heavy alcohol use, some medicines such as stomach-acid pills or water pills, or diabetes.")};
    if (id == "phosphate")
        return {tr("Phosphate"),
                tr("A mineral that works with calcium to build bones and supply the body's energy."),
                tr("Can come with reduced kidney function or with low parathyroid hormone."),
                tr("Can come with poor nutrition, heavy alcohol use, low vitamin D, or some antacids.")};

    // Liver.
    if (id == "alt")
        return {tr("ALT"),
                tr("An enzyme found mostly in the liver. It leaks into the blood when liver cells are irritated or damaged."),
                tr("Is most often from a fatty liver, alcohol, some medicines or supplements, or a virus such as hepatitis. Hard exercise can raise it for a few days."),
                tr("A low value is not a concern.")};
    if (id == "ast")
        return {tr("AST"),
                tr("An enzyme found in the liver, heart, and muscles."),
                tr("Can come from the liver (fatty liver, alcohol, hepatitis, medicines) or from muscles, after hard exercise or an injury."),
                tr("A low value is not a concern.")};
    if (id == "alp")
        return {tr("Alkaline phosphatase (ALP)"),
                tr("An enzyme from the liver's bile ducts and from bone."),
                tr("Can come from the bile ducts or liver, or from bone growth or healing. It is normally higher in teenagers and during pregnancy."),
                tr("Is uncommon; it can come with low zinc or magnesium, or poor nutrition.")};
    if (id == "ggt")
        return {tr("Gamma-GT (GGT)"),
                tr("An enzyme from the liver and bile ducts that reacts to alcohol and some medicines."),
                tr("Is often due to alcohol, a fatty liver, some medicines, or a blockage of the bile ducts."),
                tr("A low value is not a concern.")};
    if (id == "bilirubin")
        return {tr("Bilirubin"),
                tr("A yellow substance made when old red blood cells break down, cleared by the liver."),
                tr("A mildly high value is often Gilbert's syndrome, a common harmless trait. Higher values can come from the liver, the bile ducts, or red cells breaking down faster, and can turn the skin yellow."),
                tr("A low value is not a concern.")};
    if (id == "bilirubin_direct")
        return {tr("Direct bilirubin"),
                tr("The part of bilirubin that the liver has already processed."),
                tr("Can come with a blockage of the bile ducts or a liver condition."),
                tr("A low value is not a concern.")};
    if (id == "ldh")
        return {tr("LDH"),
                tr("An enzyme found in almost every cell. It rises when cells are damaged anywhere in the body."),
                tr("Is a general sign of tissue damage, from muscles, the liver, red cells, or elsewhere. It also reads falsely high when the sample was handled roughly."),
                tr("A low value is not a concern.")};
    if (id == "total_protein")
        return {tr("Total protein"),
                tr("All the proteins in your blood, mainly albumin and antibodies."),
                tr("Can come with dehydration, or with long-lasting inflammation or infection."),
                tr("Can come with poor nutrition, or with liver, kidney, or gut conditions.")};
    if (id == "albumin")
        return {tr("Albumin"),
                tr("The main protein in blood, made by the liver. It keeps fluid inside the blood vessels."),
                tr("Is usually from dehydration."),
                tr("Can come with illness or inflammation, poor nutrition, or liver or kidney conditions.")};

    // Fats.
    if (id == "cholesterol")
        return {tr("Total cholesterol"),
                tr("All the cholesterol in your blood, including both LDL and HDL."),
                tr("Raises the long-term risk of heart disease and stroke, together with other risks such as smoking, blood pressure, and family history."),
                tr("A low value is rarely a concern.")};
    if (id == "ldl")
        return {tr("LDL cholesterol"),
                tr("The \"bad\" cholesterol, which can build up in the walls of the arteries."),
                tr("Raises the risk of heart disease and stroke over the years. The right target depends on your overall risk, so it is worth discussing with a doctor."),
                tr("A low value is generally good.")};
    if (id == "hdl")
        return {tr("HDL cholesterol"),
                tr("The \"good\" cholesterol, which helps remove other cholesterol from the arteries."),
                tr("A high value is generally good."),
                tr("A low value raises the risk of heart disease. Exercise, not smoking, and a healthy weight help raise it.")};
    if (id == "triglycerides")
        return {tr("Triglycerides"),
                tr("The most common type of fat in the blood, used for energy. The usual range is for a fasting sample."),
                tr("Can be high if you ate before the test, or with being overweight, alcohol, sugary foods, or diabetes. Very high values can inflame the pancreas."),
                tr("A low value is rarely a concern.")};

    // Thyroid.
    if (id == "tsh")
        return {tr("TSH"),
                tr("The hormone the brain uses to tell the thyroid gland how hard to work. It is the main test of thyroid function."),
                tr("Usually means the thyroid is underactive, so the brain is pushing it harder."),
                tr("Usually means the thyroid is overactive, or that the dose of thyroid medicine is high.")};
    if (id == "ft4")
        return {tr("Free T4"),
                tr("The main hormone made by the thyroid gland, which sets the pace of the body's metabolism."),
                tr("Can mean the thyroid is overactive, or that the dose of thyroid medicine is high."),
                tr("Can mean the thyroid is underactive.")};
    if (id == "ft3")
        return {tr("Free T3"),
                tr("The active form of thyroid hormone."),
                tr("Can mean the thyroid is overactive."),
                tr("Can come with an underactive thyroid, or during any serious illness.")};

    // Iron.
    if (id == "ferritin")
        return {tr("Ferritin"),
                tr("The protein that stores iron. It is the best single test of the body's iron stores."),
                tr("Can come with inflammation, infection, liver conditions, heavy alcohol use, or too much stored iron."),
                tr("Means the iron stores are low, even before anemia shows, often from blood loss, heavy periods, or a diet low in iron.")};
    if (id == "iron")
        return {tr("Iron"),
                tr("The iron in your blood right now. It changes a lot over the day and after meals."),
                tr("Can come after iron supplements or a meal, or with too much stored iron."),
                tr("Can come with low iron stores or with inflammation. Ferritin says more about iron stores.")};
    if (id == "transferrin")
        return {tr("Transferrin"),
                tr("The protein that carries iron in the blood."),
                tr("Often means the body is short of iron and makes more transferrin to catch what there is."),
                tr("Can come with inflammation, poor nutrition, or liver conditions.")};
    if (id == "transferrin_saturation")
        return {tr("Transferrin saturation"),
                tr("How much of the iron-carrying protein is actually carrying iron."),
                tr("Can come after iron supplements, or with too much iron in the body."),
                tr("Usually means there is not enough iron available.")};
    if (id == "tibc")
        return {tr("Total iron-binding capacity (TIBC)"),
                tr("How much iron the blood could carry, a measure of transferrin."),
                tr("Often means the body is short of iron."),
                tr("Can come with inflammation, poor nutrition, or liver conditions.")};

    // Vitamins.
    if (id == "b12")
        return {tr("Vitamin B12"),
                tr("A vitamin needed to make red blood cells and to keep nerves healthy. It comes from animal foods."),
                tr("Is usually from supplements and not a concern on its own."),
                tr("Can come with a vegan diet, poor absorption, older age, or some medicines such as metformin or stomach-acid pills. It can cause anemia and tingling.")};
    if (id == "folate")
        return {tr("Folate"),
                tr("A B vitamin needed to make cells, especially red blood cells, and important in pregnancy."),
                tr("Is usually from supplements or fortified foods and not a concern."),
                tr("Can come with a diet low in vegetables, heavy alcohol use, poor absorption, or some medicines.")};
    if (id == "vitamin_d")
        return {tr("Vitamin D"),
                tr("A vitamin the skin makes in sunlight, needed for strong bones and muscles. Measured as 25-OH vitamin D."),
                tr("Is almost always from taking a lot of supplements."),
                tr("Is very common, especially with little sun in winter, darker skin, or staying indoors. Supplements usually fix it.")};

    // Inflammation.
    if (id == "crp")
        return {tr("C-reactive protein (CRP)"),
                tr("A protein the liver makes when there is inflammation or infection anywhere in the body."),
                tr("Shows inflammation or infection somewhere in the body, even a cold. It doesn't say where; very high values often mean a bacterial infection."),
                tr("A low value is good.")};
    if (id == "esr")
        return {tr("ESR (sedimentation rate)"),
                tr("How fast red blood cells settle in a tube, a general sign of inflammation."),
                tr("Can come with inflammation or infection, anemia, pregnancy, or older age. It is a general sign and doesn't say where."),
                tr("A low value is not a concern.")};

    // Clotting.
    if (id == "inr")
        return {tr("INR"),
                tr("How long blood takes to clot, compared with a standard. People taking warfarin usually aim for a higher range set by their doctor."),
                tr("Means blood clots more slowly, as expected with warfarin. It can also come with liver conditions or a lack of vitamin K."),
                tr("A low value is rarely a concern.")};

    return {id, {}, {}, {}};
}
