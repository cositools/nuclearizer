/*
 * MGUIOptionsDEESMEX.h
 *
 * Copyright (C) by Andreas Zoglauer.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


#ifndef __MGUIOptionsDEESMEX__
#define __MGUIOptionsDEESMEX__


////////////////////////////////////////////////////////////////////////////////


// ROOT libs:
#include <TROOT.h>
#include <TVirtualX.h>
#include <TGWindow.h>
#include <TObjArray.h>
#include <TGFrame.h>
#include <TGButton.h>
#include <MString.h>
#include <TGClient.h>

// MEGAlib libs:
#include "MGlobal.h"
#include "MGUIEFileSelector.h"
#include "MGUIEEntry.h"
#include "MGUIOptions.h"

// Nuclearizer libs:
#include "MModule.h"


// Forward declarations:


////////////////////////////////////////////////////////////////////////////////


class MGUIOptionsDEESMEX : public MGUIOptions
{
  // public Session:
 public:
  //! Default constructor
  MGUIOptionsDEESMEX(MModule* Module);
  //! Default destructor
  virtual ~MGUIOptionsDEESMEX();

  //! Process all button, etc. messages
  virtual bool ProcessMessage(long Message, long Parameter1, long Parameter2);

  //! The creation part which gets overwritten
  virtual void Create();

  // protected methods:
 protected:
  //! Actions after the Apply or OK button has been pressed
  virtual bool OnApply();


  // protected members:
 protected:
  // private members:
 private:
  //! Select which file to load
  MGUIEFileSelector* m_SimulationFileSelector;
  //! Energy calibration file name
  MGUIEFileSelector* m_EnergyCalibrationFileSelector;
  //! Dead strip file name
  MGUIEFileSelector* m_DeadStripFileSelector;
  //! Thresholds file name
  MGUIEFileSelector* m_ThresholdFileSelector;
  //! Guard ring thresholds fil ename
  MGUIEFileSelector* m_GuardRingThresholdFileSelector;
  //! Charge sharing file name
  MGUIEFileSelector* m_ChargeSharingFileSelector;
  //! Crosstalk file name
  MGUIEFileSelector* m_CrosstalkFileSelector;
  //! Charge loss file name
  MGUIEFileSelector* m_ChargeLossFileSelector;
  //! Depth calibration coefficients file name
  MGUIEFileSelector* m_DepthCalibrationCoeffsFileSelector;
  //! Depth calibration splines file name
  MGUIEFileSelector* m_DepthCalibrationSplinesFileSelector;
  //! TAC calibration file name
  MGUIEFileSelector* m_TACCalFileSelector;
  //! Strip map file name
  MGUIEFileSelector* m_StripMapFileSelector;
  //! Charge trapping correction file name
  MGUIEFileSelector* m_TrappingCorrectionFileSelector;
  //! Apply fudge factor
  TGCheckButton* m_ApplyFudgeFactorSelector;
  //! Use stop after a maximum number of events
  TGCheckButton* m_StopAfter;
  //! Entry field for the maximum number of accepted events
  MGUIEEntry* m_MaximumAcceptedEvents;
  //! ACS DEE energy correction file
  MGUIEFileSelector* m_ACSEnergyCorrectionFileSelector;
  //! ACS DEE Readout energy calibration file
  MGUIEFileSelector* m_ACSEnergyCalibrationFileSelector;
  //! Select deadtime constants file
  MGUIEFileSelector* m_DeadtimeFileSelector;
  
  //! Button to toggle noise addition to strip energies
  TGCheckButton* m_ResolutionCalibrationButton;
  //! Button to toggle shield veto effects
  TGCheckButton* m_EnableShieldVetoButton;
  //! Button to toggle guard ring veto effects
  TGCheckButton* m_EnableGuardRingVetoButton;

  //! Button to toggle noise addition to strip timings
  TGCheckButton* m_TimingResolutionCalibrationButton;


#ifdef ___CLING___
 public:
  ClassDef(MGUIOptionsDEESMEX, 1) // basic class for dialog windows
#endif
};

#endif


////////////////////////////////////////////////////////////////////////////////
