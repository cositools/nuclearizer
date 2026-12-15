/*
 * MSubModuleACSEnergyCorrection.cxx
 *
 *
 * Copyright (C) by Andreas Zoglauer, Valentina Fioretti.
 * All rights reserved.
 *
 *
 * This code implementation is the intellectual property of
 * Andreas Zoglauer, Valentina Fioretti.
 *
 * By copying, distributing or modifying the Program (or any work
 * based on the Program) you indicate your acceptance of this statement,
 * and all its terms.
 *
 */


////////////////////////////////////////////////////////////////////////////////
//
// MSubModuleACSEnergyCorrection
//
////////////////////////////////////////////////////////////////////////////////


// Include the header:
#include "MSubModuleACSEnergyCorrection.h"

// Standard libs:

// ROOT libs:
#include "TRandom.h"

// MEGAlib libs:
#include "MSubModule.h"


////////////////////////////////////////////////////////////////////////////////


#ifdef ___CLING___
ClassImp(MSubModuleACSEnergyCorrection)
#endif


////////////////////////////////////////////////////////////////////////////////


MSubModuleACSEnergyCorrection::MSubModuleACSEnergyCorrection()
    : MSubModule()
{
  // Construct an instance of MSubModuleACSEnergyCorrection

  m_Name = "DEE ACS energy correction module";
  m_ACSEnergyCorrectionFileName = "";
}


////////////////////////////////////////////////////////////////////////////////


MSubModuleACSEnergyCorrection::~MSubModuleACSEnergyCorrection()
{
  //! Delete this instance of MSubModuleACSEnergyCorrection
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSEnergyCorrection::Initialize()
{
  // Initialize the module
  m_Centroid.clear();
  m_FWHM.clear();

  //! load ACS energy correction file
  if (ParseACSEnergyCorrectionFile() == false) {
    if (g_Verbosity >= c_Error) {
      cout << "ERROR: Failed to parse ACS energy correction file " << m_ACSEnergyCorrectionFileName << endl;
    }
    return false;
  }

  return MSubModule::Initialize();
}


////////////////////////////////////////////////////////////////////////////////


void MSubModuleACSEnergyCorrection::Clear()
{
  //! Clear for the next event

  MSubModule::Clear();
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSEnergyCorrection::AnalyzeEvent(MReadOutAssembly* Event)
{
  //! Main data analysis routine, which updates the event to a new level

  if (Event == nullptr) {
    if (g_Verbosity >= c_Error) {
      cout << "ERROR: AnalyzeEvent() received nullptr event" << endl;
    }    
    return false;
  }

  // DEE ACS energy correction: for each voxel of the ACS crystal, the deposited energy is corrected following a gaussian distribution.
  // The energy centroid and the FWHM are computed with the formulas in Ciabattoni et al. 2025, using the parameters
  // of the voxel, defined in the ACS energy correction file. Each voxel has different parameters.
  // Cosima already sums the deposits in the same voxel, thus each hit is one voxel. Each voxel is corrected individually,
  // since the parameters were derived for single energy deposits:
  // offset and noise are applied once per voxel, and the corrected energies are summed per crystal afterwards

  // Energy correction
  list<MDEECrystalHit>& Hits = Event->GetDEECrystalHitListReference();
  for (MDEECrystalHit& CH : Hits) {

    const double SimulatedEnergy = CH.m_SimulatedEnergy;

    if (SimulatedEnergy < 0) {
      if (g_Verbosity >= c_Error) cout << "<ERROR>: Negative simulated energy (" << SimulatedEnergy << ")" << endl;
      return false;
    }

    MString DetectorID = CH.m_DetectorID;
    int CrystalID = CH.m_CrystalID;

    MVector VoxelInDetector = CH.m_VoxelInDetector;

    const double ACSCorrectedCentroid = NoiseACSEnergyCentroid(SimulatedEnergy, DetectorID, CrystalID, VoxelInDetector[0], VoxelInDetector[1], VoxelInDetector[2]);
    const double ACSFWHMValue = NoiseACSEnergyFWHM(SimulatedEnergy, DetectorID, CrystalID, VoxelInDetector[0], VoxelInDetector[1], VoxelInDetector[2]);

    // If FWHM not available or invalid, apply default value
    // default value, in keV, for the sigma of the gaussian noise if FWHM is not available or invalid
    const double SigmaNoiseDefault = 10;
    double CorrectedEnergyDefault = 0;
    if (ACSFWHMValue <= 0) {
      if (g_Verbosity >= c_Warning) {
        cout << "WARNING: Non-positive FWHM (" << ACSFWHMValue << ") for DetectorID = " << DetectorID << " CrystalID = " << CrystalID << " Voxel_ID = " << VoxelInDetector[0] << "," << VoxelInDetector[1] << "," << VoxelInDetector[2] << " -> applying default" << endl;
      }
      CorrectedEnergyDefault = gRandom->Gaus(SimulatedEnergy, SigmaNoiseDefault);
      CH.m_Energy = CorrectedEnergyDefault;
      continue;
    }

    double ACSSigma = ACSFWHMValue / FWHM_TO_SIGMA;
    double CorrectedEnergy = gRandom->Gaus(ACSCorrectedCentroid, ACSSigma);

    if (CorrectedEnergy < 0) {
      if (g_Verbosity >= c_Warning) {
        cout << "WARNING: Corrected energy negative (" << CorrectedEnergy << ") from centroid = " << ACSCorrectedCentroid << " sigma=" << ACSSigma << " -> setting to 0 keV" << endl;
      }
      CH.m_Energy = 0.0;
      continue;
    }

    if (g_Verbosity >= c_Info) {
      cout << "DEE ACS energy correction:" << endl;
      cout << "DetectorID: " << DetectorID << " CrystalID: " << CrystalID << " Voxel_ID: " << VoxelInDetector << endl;
      cout << "Simulated energy: " << SimulatedEnergy << endl;
      cout << "Correction FWHM: " << ACSFWHMValue << endl;
      cout << "Correction centroid: " << ACSCorrectedCentroid << endl;
      cout << "Corrected energy: " << CorrectedEnergy << endl;
    }

    CH.m_Energy = CorrectedEnergy;
  }

  // Merge hits:
  // The ACS is read out per crystal, thus the corrected energies of all voxels of the same crystal are summed.
  // The simulated energies are summed and the simulated origins of all hits are kept, the merged hit becomes crystal-only.
  // Voxel, position and hit index of the simulated deposit can't be summed: they remain those of the first hit.
  for (auto IterCH1 = Hits.begin(); IterCH1 != Hits.end(); ++IterCH1) {
    auto IterCH2 = std::next(IterCH1);
    while (IterCH2 != Hits.end()) {
      if (IterCH1->m_ROE.GetDetectorID() == IterCH2->m_ROE.GetDetectorID() && IterCH1->m_ROE.GetCrystalID() == IterCH2->m_ROE.GetCrystalID()) {
        IterCH1->m_Energy += IterCH2->m_Energy;
        IterCH1->m_SimulatedEnergy += IterCH2->m_SimulatedEnergy;
        IterCH1->m_SimulatedOrigins.splice(IterCH1->m_SimulatedOrigins.end(), IterCH2->m_SimulatedOrigins);
        IterCH2 = Hits.erase(IterCH2);
      } else {
        ++IterCH2;
      }
    }
    IterCH1->m_ROE.ClearVoxelIDs();
  }

  return true;
}


////////////////////////////////////////////////////////////////////////////////


void MSubModuleACSEnergyCorrection::Finalize()
{
  //! Finalize the analysis - do all cleanup, i.e., undo Initialize()
  m_Centroid.clear();
  m_FWHM.clear();

  MSubModule::Finalize();
}

//! centroid and fwhm for the gaussian noise
double MSubModuleACSEnergyCorrection::NoiseACSEnergyCentroid(double Energy, MString DetectorID, int CrystalID, int VoxelXID, int VoxelYID, int VoxelZID)
{

  MReadOutElementVoxel3D hit_V;
  hit_V.SetDetectorID(DetectorID);
  hit_V.SetCrystalID(CrystalID);
  hit_V.SetVoxelXID(VoxelXID);
  hit_V.SetVoxelYID(VoxelYID);
  hit_V.SetVoxelZID(VoxelZID);

  double CorrectedCentroid = 0.0;

  auto it = m_Centroid.find(hit_V);
  if (it != m_Centroid.end()) {
    TF1* GaussCentroid = it->second.get();
    if (GaussCentroid == nullptr) {
        if (g_Verbosity >= c_Error) {
            cout << "ERROR: Null TF1 pointer for centroid map entry" << endl;
        }
        return Energy;
    } else {
        CorrectedCentroid = GaussCentroid->Eval(Energy);
    }
  } else {
      if (g_Verbosity >= c_Error) {
          cout << "ERROR: Centroid correction not found for ACS " << DetectorID << ", " << CrystalID << " and voxel (" << VoxelXID << "," << VoxelYID << "," << VoxelZID << ")" << endl;
      }
      return Energy;
  }

  return CorrectedCentroid;
}

double MSubModuleACSEnergyCorrection::NoiseACSEnergyFWHM(double Energy, MString DetectorID, int CrystalID, int VoxelXID, int VoxelYID, int VoxelZID)
{

  MReadOutElementVoxel3D hit_V;
  hit_V.SetDetectorID(DetectorID);
  hit_V.SetCrystalID(CrystalID);
  hit_V.SetVoxelXID(VoxelXID);
  hit_V.SetVoxelYID(VoxelYID);
  hit_V.SetVoxelZID(VoxelZID);

  double FWHM_value = 0.0;

  auto it_fwhm = m_FWHM.find(hit_V);
  // default value, in keV, for the sigma of the gaussian noise if FWHM is not available or invalid
  const double SigmaNoiseDefault = 10;
  // converting from Sigma to FWHM
  const double FWHMNoiseDefault = SigmaNoiseDefault * FWHM_TO_SIGMA;
    
  if (it_fwhm != m_FWHM.end()) {
    TF1* GaussFWHM = it_fwhm->second.get();
    if (GaussFWHM == nullptr) {
        if (g_Verbosity >= c_Error) {
            cout << "ERROR: Null TF1 pointer for fwhm map entry" << endl;
        }
        return FWHMNoiseDefault;
    }
    FWHM_value = GaussFWHM->Eval(Energy); 
  } else {
      if (g_Verbosity >= c_Error) {
          cout << "ERROR: FWHM correction not found for ACS " << DetectorID << " - " << CrystalID << " and voxel (" << VoxelXID << "," << VoxelYID << "," << VoxelZID << ")" << endl;
      }
      return FWHMNoiseDefault;
  }


  return FWHM_value;
}

bool MSubModuleACSEnergyCorrection::ParseACSEnergyCorrectionFile()
{

  if (m_ACSEnergyCorrectionFileName == "") {
    if (g_Verbosity >= c_Error) cout << "ERROR: ACS energy correction filename is empty." << endl;
    return false;
  }

  MParser Parser;
  if (Parser.Open(m_ACSEnergyCorrectionFileName, MFile::c_Read) == false) {
    if (g_Verbosity >= c_Error) cout << "Unable to open ACS energy correction file " << m_ACSEnergyCorrectionFileName << endl;
    return false;
  }

  unsigned int Parsed = 0;
  unsigned int Skipped = 0;

  for (unsigned int i = 0; i < Parser.GetNLines(); i++) {
    unsigned int NTokens = Parser.GetTokenizerAt(i)->GetNTokens();
    if (NTokens == 0)
      continue; // skip empty lines

    // Skip comment lines
    if (Parser.GetTokenizerAt(i)->GetTokenAtAsString(0).BeginsWith("#"))
      continue;

    if (NTokens != 12) {
      if (g_Verbosity >= c_Warning) {
        cout << "WARNING: Line " << i << ": expected 12 tokens, got " << NTokens << " (skipping)" << endl;
      }
      ++Skipped;
      continue;
    } // this shouldn't happen but just in case

    // For each voxel of the ACS crystal, the deposited energy is corrected generating a random energy correction following a gaussian distribution. The energy centroid and the fwhm can be computed from the parameters below (Ciabattoni et al. 2025)

    // Detector ID
    MString DetectorID = Parser.GetTokenizerAt(i)->GetTokenAtAsString(0);
    // Crystal ID
    int CrystalID = Parser.GetTokenizerAt(i)->GetTokenAtAsInt(1);
    // MEGAlib voxel X, Y, Z ID
    int VoxelXID = Parser.GetTokenizerAt(i)->GetTokenAtAsInt(2);
    int VoxelYID = Parser.GetTokenizerAt(i)->GetTokenAtAsInt(3);
    int VoxelZID = Parser.GetTokenizerAt(i)->GetTokenAtAsInt(4);
    // model parameters
    // centroid: E_measured = m*E_true + q
    double Par_m = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(7);
    double Par_q = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(8);
    // FWHM = sqrt(a^2 + b^2*E_true + c^2*E_true^2)
    double Par_a = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(9);
    double Par_b = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(10);
    double Par_c = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(11);

    MReadOutElementVoxel3D V;

    V.SetDetectorID(DetectorID);
    V.SetCrystalID(CrystalID);
    V.SetVoxelXID(VoxelXID);
    V.SetVoxelYID(VoxelYID);
    V.SetVoxelZID(VoxelZID);

    //TF1* GaussCentroid = new TF1("centroid_" + DetectorID + "_" + MString(CrystalID) + "_" + MString(VoxelXID) + "_" +MString(VoxelYID)  + "_" + MString(VoxelZID), "[0]*x + [1]");
      
    auto GaussCentroid = make_unique<TF1>("centroid_" + DetectorID + "_" + MString(CrystalID) + "_" + MString(VoxelXID) + "_" + MString(VoxelYID) + "_" + MString(VoxelZID), "[0]*x + [1]");  
    
    GaussCentroid->SetParameter(0, Par_m);
    GaussCentroid->SetParameter(1, Par_q);

    auto GaussFWHM = make_unique<TF1>("fwhm_" + DetectorID + "_" + MString(CrystalID) + "_" + MString(VoxelXID)  + "_" + MString(VoxelYID)  + "_" + MString(VoxelZID), "sqrt([0]**2 + ([1]**2)*x + ([2]**2)*(x**2))");
    GaussFWHM->SetParameter(0, Par_a);
    GaussFWHM->SetParameter(1, Par_b);
    GaussFWHM->SetParameter(2, Par_c);

    m_Centroid[V] = move(GaussCentroid);
    m_FWHM[V] = move(GaussFWHM);

    ++Parsed;
  }

  if (Parsed == 0) {
    if (g_Verbosity >= c_Error) cout << "ERROR: Parsed 0 valid correction lines from " << m_ACSEnergyCorrectionFileName << endl;
    return false;
  }

  if (Skipped > 0) {
    if (g_Verbosity >= c_Warning) cout << "WARNING: Skipped " << Skipped << " line(s) while parsing " << m_ACSEnergyCorrectionFileName << endl;
  }

  return true;
}

////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSEnergyCorrection::ReadXmlConfiguration(MXmlNode* Node)
{
  //! Read the configuration data from an XML node

  MXmlNode* ACSEnergyCorrectionFileName = Node->GetNode("ACSEnergyCorrectionFileName");
  if (ACSEnergyCorrectionFileName != nullptr) {
    m_ACSEnergyCorrectionFileName = ACSEnergyCorrectionFileName->GetValue();
  }


  return true;
}


////////////////////////////////////////////////////////////////////////////////


MXmlNode* MSubModuleACSEnergyCorrection::CreateXmlConfiguration(MXmlNode* Node)
{
  //! Create an XML node tree from the configuration

  new MXmlNode(Node, "ACSEnergyCorrectionFileName", m_ACSEnergyCorrectionFileName);


  return Node;
}


// MSubModuleACSEnergyCorrection.cxx: the end...
////////////////////////////////////////////////////////////////////////////////
