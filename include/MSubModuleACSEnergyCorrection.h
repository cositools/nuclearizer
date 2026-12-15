/*
 * MSubModuleACSEnergyCorrection.h
 *
 * Copyright (C) by Andreas Zoglauer, Valentina Fioretti.
 * All rights reserved.
 *
 * Please see the source-file for the copyright-notice.
 *
 */


#ifndef __MSubModuleACSEnergyCorrection__
#define __MSubModuleACSEnergyCorrection__


////////////////////////////////////////////////////////////////////////////////


// Standard libs:

// ROOT libs:

// MEGAlib libs:
#include "MGlobal.h"
#include "MSubModule.h"

// based on MEGAlib library but created for Nuclearizer
#include "MReadOutElementVoxel3D.h"

// Forward declarations:


////////////////////////////////////////////////////////////////////////////////


class MSubModuleACSEnergyCorrection : public MSubModule
{
  // public interface:
 public:
    
  //! Constant definition
  static inline constexpr double FWHM_TO_SIGMA = 2.354820045;
  
  //! Default constructor
  MSubModuleACSEnergyCorrection();

  //! No copy constructor
  MSubModuleACSEnergyCorrection(const MSubModuleACSEnergyCorrection&) = delete;
  //! No copy assignment
  MSubModuleACSEnergyCorrection& operator=(const MSubModuleACSEnergyCorrection&) = delete;
  //! No move constructors
  MSubModuleACSEnergyCorrection(MSubModuleACSEnergyCorrection&&) = delete;
  //! No move operators
  MSubModuleACSEnergyCorrection& operator=(MSubModuleACSEnergyCorrection&&) = delete;

  //! Default destructor
  virtual ~MSubModuleACSEnergyCorrection();

  //! Set ACS energy correction file name
  void SetACSEnergyCorrectionFileName(const MString& FileName)
  {
    m_ACSEnergyCorrectionFileName = FileName;
  }
  //! Get ACS energy correction file name
  MString GetACSEnergyCorrectionFileName() const
  {
    return m_ACSEnergyCorrectionFileName;
  }

  //! Initialize the module
  virtual bool Initialize();

  //! Clear event data from the module
  virtual void Clear();

  //! Main data analysis routine, which updates the event to a new level
  virtual bool AnalyzeEvent(MReadOutAssembly* Event);

  //! Finalize the module
  virtual void Finalize();

  //! Read the configuration data from an XML node
  virtual bool ReadXmlConfiguration(MXmlNode* Node);
  //! Create an XML node tree from the configuration
  virtual MXmlNode* CreateXmlConfiguration(MXmlNode* Node);


  // protected methods:
 protected:
  //! Read in and parse the ACS energy correction file (fwhm and centroid)
  bool ParseACSEnergyCorrectionFile();
  //! noise ACS energy
  double NoiseACSEnergyCentroid(double Energy, MString DetectorID, int CrystalID, int VoxelXID, int VoxelYID, int VoxelZID);
  double NoiseACSEnergyFWHM(double Energy, MString DetectorID, int CrystalID, int VoxelXID, int VoxelYID, int VoxelZID);

  // private methods:
 private:
  // protected members:
 protected:
  //! ACS energy correction file name
  MString m_ACSEnergyCorrectionFileName;

  // private members:
 private:
  //! Calibration map between Voxel3D read-out element and the energy resolution parameters
  map<MReadOutElementVoxel3D, unique_ptr<TF1>> m_Centroid;
  map<MReadOutElementVoxel3D, unique_ptr<TF1>> m_FWHM;

#ifdef ___CLING___
 public:
  ClassDef(MSubModuleACSEnergyCorrection, 0) // no description
#endif
};

#endif


////////////////////////////////////////////////////////////////////////////////
