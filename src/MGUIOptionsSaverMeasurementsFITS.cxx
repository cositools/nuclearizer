/*
 * MGUIOptionsSaverMeasurementsFITS.cxx
 *
 *
 * Copyright (C) by Andreas Zoglaue, WingYeung Ma.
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


// Include the header:
#include "MGUIOptionsSaverMeasurementsFITS.h"

// Standard libs:

// ROOT libs:
#include <TSystem.h>
#include <TGLabel.h>
#include <TGResourcePool.h>

// MEGAlib libs:
#include "MString.h"
#include "MStreams.h"
#include "MModuleSaverMeasurementsFITS.h"


////////////////////////////////////////////////////////////////////////////////


#ifdef ___CLING___
ClassImp(MGUIOptionsSaverMeasurementsFITS)
#endif


////////////////////////////////////////////////////////////////////////////////


MGUIOptionsSaverMeasurementsFITS::MGUIOptionsSaverMeasurementsFITS(MModule* Module)
  : MGUIOptions(Module)
{
  // standard constructor
}


////////////////////////////////////////////////////////////////////////////////


MGUIOptionsSaverMeasurementsFITS::~MGUIOptionsSaverMeasurementsFITS()
{
  // kDeepCleanup is activated
}


////////////////////////////////////////////////////////////////////////////////


void MGUIOptionsSaverMeasurementsFITS::Create()
{
  PreCreate();

  TGLayoutHints* LabelLayout = new TGLayoutHints(kLHintsTop | kLHintsCenterX | kLHintsExpandX, 10, 10, 10, 10);

  m_FileSelectorFITS = new MGUIEFileSelector(m_OptionsFrame, "Please select output FITS file:",
    dynamic_cast<MModuleSaverMeasurementsFITS*>(m_Module)->GetFileName());
  m_FileSelectorFITS->SetFileType("FITS file", "*.fits");
  m_FileSelectorFITS->SetFileType("FITS file", "*.fit");
  m_OptionsFrame->AddFrame(m_FileSelectorFITS, LabelLayout);

  m_FileSelectorSAA = new MGUIEFileSelector(m_OptionsFrame, "Please select the SAA file:",
    dynamic_cast<MModuleSaverMeasurementsFITS*>(m_Module)->GetSAAFileName());
  m_FileSelectorSAA->SetFileType("SAA file", "*.csv");
  m_OptionsFrame->AddFrame(m_FileSelectorSAA, LabelLayout);

  m_FileSelectorAttitude = new MGUIEFileSelector(m_OptionsFrame, "Please select the attitude file (L2 Galactic columns):",
    dynamic_cast<MModuleSaverMeasurementsFITS*>(m_Module)->GetAttitudeFileName());
  m_FileSelectorAttitude->SetFileType("Attitude file", "*.fits");
  m_OptionsFrame->AddFrame(m_FileSelectorAttitude, LabelLayout);

  PostCreate();
}


////////////////////////////////////////////////////////////////////////////////


bool MGUIOptionsSaverMeasurementsFITS::ProcessMessage(long Message, long Parameter1, long Parameter2)
{
  // Modify here if you have more buttons

  bool Status = true;

  switch (GET_MSG(Message)) {
  case kC_COMMAND:
    switch (GET_SUBMSG(Message)) {
    case kCM_BUTTON:
      break;
     default:
      break;
    }
    break;
  default:
    break;
  }

  if (Status == false) {
    return false;
  }

  // Call also base class
  return MGUIOptions::ProcessMessage(Message, Parameter1, Parameter2);
}


////////////////////////////////////////////////////////////////////////////////


bool MGUIOptionsSaverMeasurementsFITS::OnApply()
{
  // Modify this to store the data in the module!

  dynamic_cast<MModuleSaverMeasurementsFITS*>(m_Module)->SetFileName(m_FileSelectorFITS->GetFileName());
  dynamic_cast<MModuleSaverMeasurementsFITS*>(m_Module)->SetSAAFileName(m_FileSelectorSAA->GetFileName());
  dynamic_cast<MModuleSaverMeasurementsFITS*>(m_Module)->SetAttitudeFileName(m_FileSelectorAttitude->GetFileName());

  return true;
}


// MGUIOptionsSaverMeasurementsFITS: the end...
////////////////////////////////////////////////////////////////////////////////
