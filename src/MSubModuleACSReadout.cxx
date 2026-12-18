/*
 * MSubModuleACSReadout.cxx
 *
 *
 * Copyright (C) by Andreas Zoglauer, Valentina Fioretti.
 * All rights reserved.
 *
 *
 * This code implementation is the intellectual property of
 * Andreas Zoglauer.
 *
 * By copying, distributing or modifying the Program (or any work
 * based on the Program) you indicate your acceptance of this statement,
 * and all its terms.
 *
 */


////////////////////////////////////////////////////////////////////////////////
//
// MSubModuleACSReadout
//
////////////////////////////////////////////////////////////////////////////////


// Include the header:
#include "MSubModuleACSReadout.h"

// Standard libs:
#include <cmath>
#include <list>

// ROOT libs:

// MEGAlib libs:
#include "MDEECrystalHit.h"
#include "MParser.h"
#include "MSubModule.h"


////////////////////////////////////////////////////////////////////////////////


#ifdef ___CLING___
ClassImp(MSubModuleACSReadout)
#endif


constexpr unsigned int MSubModuleACSReadout::m_NumberOfCSVColumns;
constexpr unsigned int MSubModuleACSReadout::m_ChannelIdentifierColumn;
constexpr unsigned int MSubModuleACSReadout::m_QuadraticCoefficientColumn;
constexpr unsigned int MSubModuleACSReadout::m_LinearCoefficientColumn;
constexpr unsigned int MSubModuleACSReadout::m_ConstantCoefficientColumn;
constexpr double MSubModuleACSReadout::m_MaxADCRange;


////////////////////////////////////////////////////////////////////////////////


MSubModuleACSReadout::MSubModuleACSReadout() : MSubModule()
{
  // Construct an instance of MSubModuleACSReadout

  m_Name = "DEE ACS readout module";
}


////////////////////////////////////////////////////////////////////////////////


MSubModuleACSReadout::~MSubModuleACSReadout()
{
  // Delete this instance of MSubModuleACSReadout
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSReadout::Initialize()
{
  // Initialize the module

  if (ParseACSReadoutFile() == false) {
    if (g_Verbosity >= c_Error) cout << "ERROR: Failed to parse ACS readout calibration file "
                                    << m_ACSEnergyCalibrationFileName << endl;
    return false;
  }

  return MSubModule::Initialize();
}


////////////////////////////////////////////////////////////////////////////////


void MSubModuleACSReadout::Clear()
{
  // Clear for the next event

  MSubModule::Clear();
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSReadout::AnalyzeEvent(MReadOutAssembly* Event)
{
  // Convert each ACS hit energy into the corresponding ADC value

  std::list<MDEECrystalHit>& Hits = Event->GetDEECrystalHitListReference();

  for (MDEECrystalHit& CrystalHit: Hits) {
    // GetADC() returns a double while m_ADC is an unsigned int: the range checks are done on the double,
    // since a negative double can't be converted to an unsigned int
    double ADC = GetADC(CrystalHit.m_Energy, CrystalHit.m_DetectorID, CrystalHit.m_CrystalID);

    if (ADC > m_MaxADCRange) {
      if (g_Verbosity >= c_Warning) cout << "ACS has ADC value above the maximum range defined as "
                                          << m_MaxADCRange << endl;
      ADC = m_MaxADCRange;
    }

    if (ADC < 0.0) {
      if (g_Verbosity >= c_Warning) cout << "ACS has ADC value below 0, set to 0" << endl;
      ADC = 0.0;
    }

    // Round to the nearest ADC channel, as MSubModuleStripReadout does
    CrystalHit.m_ADC = static_cast<unsigned int>(lround(ADC));
  }

  return true;
}


////////////////////////////////////////////////////////////////////////////////


void MSubModuleACSReadout::Finalize()
{
  // Finalize the analysis - do all cleanup, i.e., undo Initialize()

  MSubModule::Finalize();
}


////////////////////////////////////////////////////////////////////////////////


double MSubModuleACSReadout::GetADC(double Energy,
                                       const MString& DetectorID,
                                       unsigned int CrystalID)
{
  // The two-argument constructor intentionally creates a detector/crystal-only map key.
  const MReadOutElementVoxel3D ReadOutElement(DetectorID, CrystalID);

  const auto CalibrationIterator = m_ACSEnergyCalibration.find(ReadOutElement);
  if (CalibrationIterator == m_ACSEnergyCalibration.end()) {
    if (g_Verbosity >= c_Error) cout << "ERROR: ACS energy-to-ADC calibration not found for detector "
                                      << DetectorID << " and crystal " << CrystalID << endl;
    return 0.0;
  }

  const double QuadraticCoefficient = CalibrationIterator->second.m_QuadraticCoefficient;
  const double LinearCoefficient = CalibrationIterator->second.m_LinearCoefficient;
  const double ConstantCoefficient = CalibrationIterator->second.m_ConstantCoefficient;

  // The NRL CSV calibration directly provides ADC as a function of energy:
  // ADC = A*Energy^2 + B*Energy + C
  const double ADC = QuadraticCoefficient * Energy * Energy +
                     LinearCoefficient * Energy +
                     ConstantCoefficient;

  if (g_Verbosity >= c_Info) {
    cout << "DEE ACS energy-to-ADC conversion:" << endl;
    cout << "Channel: " << DetectorID << "-" << CrystalID << endl;
    cout << "Energy: " << Energy << endl;
    cout << "ADC: " << ADC << endl;
  }

  return ADC;
}


////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSReadout::ParseACSReadoutFile()
{

  m_ACSEnergyCalibration.clear();

  if (m_ACSEnergyCalibrationFileName == "") {
    if (g_Verbosity >= c_Error) cout << "ERROR: ACS readout calibration filename is empty." << endl;
    return false;
  }

  // The ACS readout calibration file is a comma-separated CSV file
  MParser Parser(',');
  if (Parser.Open(m_ACSEnergyCalibrationFileName, MFile::c_Read) == false) {
    if (g_Verbosity >= c_Error) cout << "Unable to open ACS readout calibration file " << m_ACSEnergyCalibrationFileName << endl;
    return false;
  }

  unsigned int Parsed = 0;
  unsigned int Skipped = 0;

  for (unsigned int i = 0; i < Parser.GetNLines(); i++) {
    unsigned int NTokens = Parser.GetTokenizerAt(i)->GetNTokens();
    if (NTokens == 0)
      continue; // skip empty lines

    // Skip the two header lines of the NRL calibration CSV
    MString FirstToken = Parser.GetTokenizerAt(i)->GetTokenAtAsString(0);
    if (FirstToken == "Detector Meta Data" || FirstToken == "scb")
      continue;

    if (NTokens != m_NumberOfCSVColumns) {
      if (g_Verbosity >= c_Warning) {
        cout << "WARNING: Line " << i << ": expected " << m_NumberOfCSVColumns
             << " tokens, got " << NTokens << " (skipping)" << endl;
      }
      ++Skipped;
      continue;
    } // this shouldn't happen but just in case

    // sipm_crystal contains the detector and crystal identifier, e.g. Z1-0
    MString ChannelIdentifier = Parser.GetTokenizerAt(i)->GetTokenAtAsString(m_ChannelIdentifierColumn);
    MTokenizer ChannelTokenizer('-', false);
    ChannelTokenizer.Analyze(ChannelIdentifier);

    if (ChannelTokenizer.GetNTokens() != 2) {
      if (g_Verbosity >= c_Warning) {
        cout << "WARNING: Line " << i << ": invalid sipm_crystal value "
             << ChannelIdentifier << " (skipping)" << endl;
      }
      ++Skipped;
      continue;
    }

    // Detector ID and crystal ID
    MString DetectorID = ChannelTokenizer.GetTokenAtAsString(0);
    unsigned int CrystalID = ChannelTokenizer.GetTokenAtAsUnsignedInt(1);

    // ADC = a*Energy^2 + b*Energy + c
    ACSEnergyCalibration Calibration;
    Calibration.m_QuadraticCoefficient = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(m_QuadraticCoefficientColumn);
    Calibration.m_LinearCoefficient = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(m_LinearCoefficientColumn);
    Calibration.m_ConstantCoefficient = Parser.GetTokenizerAt(i)->GetTokenAtAsDouble(m_ConstantCoefficientColumn);

    MReadOutElementVoxel3D ReadOutElement(DetectorID, CrystalID);

    if (m_ACSEnergyCalibration.find(ReadOutElement) != m_ACSEnergyCalibration.end()) {
      if (g_Verbosity >= c_Warning) {
        cout << "WARNING: Duplicate ACS calibration for detector " << DetectorID
             << " and crystal " << CrystalID << " on line " << i
             << "; replacing previous entry" << endl;
      }
    }

    m_ACSEnergyCalibration[ReadOutElement] = Calibration;

    ++Parsed;
  }

  if (Parsed == 0) {
    if (g_Verbosity >= c_Error) cout << "ERROR: Parsed 0 valid calibration lines from " << m_ACSEnergyCalibrationFileName << endl;
    return false;
  }

  if (Skipped > 0) {
    if (g_Verbosity >= c_Warning) cout << "WARNING: Skipped " << Skipped << " line(s) while parsing " << m_ACSEnergyCalibrationFileName << endl;
  }

  return true;
}

////////////////////////////////////////////////////////////////////////////////


bool MSubModuleACSReadout::ReadXmlConfiguration(MXmlNode* Node)
{
  // Read the configuration data from an XML node

  MXmlNode* ACSEnergyCalibrationFileName = Node->GetNode("ACSEnergyCalibrationFileName");
  if (ACSEnergyCalibrationFileName != nullptr) {
    m_ACSEnergyCalibrationFileName = ACSEnergyCalibrationFileName->GetValue();
  }

  return true;
}


////////////////////////////////////////////////////////////////////////////////


MXmlNode* MSubModuleACSReadout::CreateXmlConfiguration(MXmlNode* Node)
{
  // Create an XML node tree from the configuration

  new MXmlNode(Node, "ACSEnergyCalibrationFileName", m_ACSEnergyCalibrationFileName);

  return Node;
}


// MSubModuleACSReadout.cxx: the end...
////////////////////////////////////////////////////////////////////////////////


