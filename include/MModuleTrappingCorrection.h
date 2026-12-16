/*
 * MModuleTrappingCorrection.h
 *
 * Copyright (C) 2008-2008 by Andreas Zoglauer.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


#ifndef __MModuleTrappingCorrection__
#define __MModuleTrappingCorrection__


////////////////////////////////////////////////////////////////////////////////


// Standard libs:
#include <unordered_map>
#include <vector>
#include <numeric>
#include <cmath>

// ROOT libs:

// MEGAlib libs:
#include "MGlobal.h"
#include "MModule.h"
#include "MGUIEEntry.h"



// Nuclearizer libs:
#include "MGUIExpoPlotSpectrum.h"
#include "MModuleEnergyCalibration.h"
#include "MGUIExpoTrappingCorrection.h"
#include "MGUIOptionsTrappingCorrection.h"
#include "MModuleDepthCalibration.h"

// Forward declarations:


////////////////////////////////////////////////////////////////////////////////


class MModuleTrappingCorrection : public MModule
{
  // public interface:
 public:
  //! Default constructor
  MModuleTrappingCorrection();
  //! Default destructor
  virtual ~MModuleTrappingCorrection();
  
  //! Create a new object of this class 
  virtual MModuleTrappingCorrection* Clone() { return new MModuleTrappingCorrection(); }

  //! Initialize the module
  virtual bool Initialize();
  //! Finalize the module
  virtual void Finalize();

  //! Create the expos
  virtual void CreateExpos();

  //! Main data analysis routine, which updates the event to a new level 
  virtual bool AnalyzeEvent(MReadOutAssembly* Event);

  //! Show the options GUI
  virtual void ShowOptionsGUI();

  //! Set filename for SimCCE file
  void SetTrappingCorrectionFileName( const MString& FileName) { m_TrappingCorrectionFileName = FileName; }
  //! Get filename for SimCCE file
  MString GetTrappingCorrectionFileName() const { return m_TrappingCorrectionFileName; }

  //! Read the XML configuration
  bool ReadXmlConfiguration(MXmlNode* Node);
  //! Create the XML configuration
  MXmlNode* CreateXmlConfiguration();

  //! Set the photopeak mu value
  void SetPhotopeakMu(double mu) { m_PhotopeakMu = mu; }
  //! Get the photopeak mu value
  double GetPhotopeakMu() const  { return m_PhotopeakMu; }

  //! Load in the specified SimCCE file
  bool LoadTrappingCorrectionFile(MString FName);

  //! Get the sim-based scaling factor given the depth value and detector ID for the LV (isLV == true) or HV (isLV == false) energy
  double GetSimBasedScalingFactor(double DepthVal, unsigned int DetectorID, bool isLV);

  //! Set depth calibration module
  void SetDepthCalibration(MModuleDepthCalibration* DepthCalibration) {
    m_DepthCalibration = DepthCalibration;
  }

  // protected methods:
 protected:

  //! Get the Sim-based corrected energy given the depth value, uncorrected energy, and the sorted Sim CCE values
  double GetSimBasedCorrectedEnergy(double DepthVal, double UncorrectedEnergy, const vector<double>& Depths, const vector<double>& SimCCESortedE, const vector<double>& SimCCESortedH, double paramB, double paramC);

  //! Get the Sim-based scaling factor given the depth value, uncorrected energy, and the sorted Sim CCE values
  double GetSimBasedScalingFactor(double DepthVal, const vector<double>& Depths, const vector<double>& SimCCESortedE, const vector<double>& SimCCESortedH, double paramB, double paramC);

  //! Interpolate a value given x, xp, and fp
  double Interpolate(double x, const vector<double>& xp, const vector<double>& fp);



  // private methods
  private:


  // protected members:
 protected:

  double m_SimCCE_Energy;
  MString m_TrappingCorrectionFileName;
 
  vector<unsigned int> m_DetectorIDs;
  MModuleEnergyCalibration* m_EnergyCalibration;
  MGUIExpoTrappingCorrection* m_ExpoTrappingCorrection;

  bool m_TrappingCorrectionFileIsLoaded;

  // private members:
 private:

  //! Pointer to the depth calibration module
  MModuleDepthCalibration* m_DepthCalibration = nullptr;

  //! Updated GUI to display the energy histogram
  MGUIExpoTrappingCorrection* m_ExpoSpectrum;

  //! Button for toggling log scale on the energy histogram
  TGCheckButton* m_LogYButton;

  //! Default centroid value
  double m_PhotopeakMu = 661.7; 

  //! struct definition for trapping parameters and CCE curves for each detector
  struct DetectorTrappingData {
    double m_ParamA_HV = 1.0;
    double m_ParamA_LV = 1.0;
    double m_ParamB    = 0.0;
    double m_ParamC    = 0.0;

    vector<double> m_Depths;
    vector<double> m_CCEs_HV_e;
    vector<double> m_CCEs_HV_h;
    vector<double> m_CCEs_LV_e;
    vector<double> m_CCEs_LV_h;
  };

  //! Helper method using the struct pointer
  DetectorTrappingData* GetDetectorData(unsigned int DetID) {
    if (m_DetectorParamMap.find(DetID) == m_DetectorParamMap.end()) return nullptr;
    return &m_DetectorParamMap[DetID];
  };

  //! Stores trapping parameters and CCE curves for all loaded detectors
  map<unsigned int, DetectorTrappingData> m_DetectorParamMap; 


#ifdef ___CLING___
 public:
  ClassDef(MModuleTrappingCorrection, 0) // no description
#endif

};

#endif


////////////////////////////////////////////////////////////////////////////////
