/*
 * MGUIOptionsSaverMeasurementsFITS.h
 *
 * Copyright (C) by Andreas Zoglauer, WingYeung Ma.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


#ifndef __MGUIOptionsSaverMeasurementsFITS__
#define __MGUIOptionsSaverMeasurementsFITS__


////////////////////////////////////////////////////////////////////////////////


// ROOT libs:
#include <TROOT.h>
#include <TVirtualX.h>
#include <TGWindow.h>
#include <TObjArray.h>
#include <TGFrame.h>
#include <TGButton.h>
#include <TGClient.h>
#include <TGComboBox.h>

// MEGAlib libs:
#include "MGlobal.h"
#include <MString.h>
#include "MGUIEFileSelector.h"
#include "MGUIOptions.h"

// Nuclearizer libs:
#include "MModule.h"


// Forward declarations:


////////////////////////////////////////////////////////////////////////////////


//! UI settings for the FITS measurements saver
class MGUIOptionsSaverMeasurementsFITS : public MGUIOptions
{
  // public Session:
 public:
  //! Default constructor
  MGUIOptionsSaverMeasurementsFITS(MModule* Module);
  //! Default destructor
  virtual ~MGUIOptionsSaverMeasurementsFITS();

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
  //! Select which FITS file to save to
  MGUIEFileSelector* m_FileSelectorFITS;
  //! Select the SAA file (CSV) used to write the GTI
  MGUIEFileSelector* m_FileSelectorSAA;
  //! Select the attitude file used to write the L2 Galactic columns
  MGUIEFileSelector* m_FileSelectorAttitude;

  //! Select output level: L1b or L2



#ifdef ___CLING___
 public:
  ClassDef(MGUIOptionsSaverMeasurementsFITS, 1) // basic class for dialog windows
#endif

};

#endif


////////////////////////////////////////////////////////////////////////////////
