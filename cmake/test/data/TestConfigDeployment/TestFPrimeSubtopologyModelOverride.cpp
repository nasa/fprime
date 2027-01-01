// ======================================================================
// \title  TestFPrimeSubtopologyModelOverride.cpp
// \brief  cpp file for subtopology config override testing
//
// \description this file will fail to compile if the subtopology model
//    (FileHandlingCfdpConfig.fpp) was not overridden using the F Prime
//    configuration build system
// ======================================================================
#include "Svc/Subtopologies/FileHandlingCfdp/FileHandlingCfdpConfig/FppConstantsAc.hpp"
static_assert(FileHandlingCfdpConfig::BASE_ID == 0x0A000000, "FileHandlingCfdpConfig.fpp model override failed");
