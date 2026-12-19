/** @file
*
*  Copyright (c) 2018, Linaro Ltd. All rights reserved.
*
*  This program and the accompanying materials
*  are licensed and made available under the terms and conditions of the BSD License
*  which accompanies this distribution.  The full text of the license may be found at
*  http://opensource.org/licenses/bsd-license.php
*
*  THE PROGRAM IS DISTRIBUTED UNDER THE BSD LICENSE ON AN "AS IS" BASIS,
*  WITHOUT WARRANTIES OR REPRESENTATIONS OF ANY KIND, EITHER EXPRESS OR IMPLIED.
*
**/

#include <Guid/EventGroup.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Library/IoLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/SerialPortLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootManagerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

#include <Protocol/Cpu.h>
#include <Protocol/DevicePathFromText.h>
#include <Protocol/EmbeddedGpio.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/PlatformBootManager.h>
#include <Protocol/EFITlmm.h>

#include "msm8998Dxe.h"

EFI_CPU_ARCH_PROTOCOL     *gCpu;

/*
 * LG V30 (joan) touch power sequencing.
 * STM FTM4 panel: VDD_EN = TLMM GPIO 85, VIO_EN = TLMM GPIO 86, RESET = GPIO 89.
 * The touch controller needs these high (and reset released) or the I2C bus
 * never gets an ACK. Doing it here keeps the pins driven for the whole OS
 * lifetime, since Windows never touches them on this port.
 */
VOID
TouchPowerOn (
  IN VOID
  )
{
  EFI_STATUS              Status;
  EFI_QCOM_TLMM_PROTOCOL *Tlmm;
  UINT32                  Cfg;

  Tlmm  = NULL;
  Status = gBS->LocateProtocol (&gQcomTlmmProtocolGuid, NULL, (VOID **)&Tlmm);
  if (EFI_ERROR (Status) || Tlmm == NULL) {
    DEBUG ((EFI_D_WARN, "msm8998Dxe: TLMM protocol not available (%r)\n", Status));
    return;
  }

  /* VDD_EN high */
  Cfg = EFI_GPIO_CFG (85, 0, GPIO_OUTPUT, GPIO_NO_PULL, GPIO_2MA);
  Tlmm->ConfigGpio (Cfg, TLMM_GPIO_ENABLE);
  Tlmm->GpioOut (Cfg, GPIO_HIGH_VALUE);

  /* VIO_EN high */
  Cfg = EFI_GPIO_CFG (86, 0, GPIO_OUTPUT, GPIO_NO_PULL, GPIO_2MA);
  Tlmm->ConfigGpio (Cfg, TLMM_GPIO_ENABLE);
  Tlmm->GpioOut (Cfg, GPIO_HIGH_VALUE);

  gBS->Stall (5000);

  /* RESET low -> high */
  Cfg = EFI_GPIO_CFG (89, 0, GPIO_OUTPUT, GPIO_NO_PULL, GPIO_2MA);
  Tlmm->ConfigGpio (Cfg, TLMM_GPIO_ENABLE);
  Tlmm->GpioOut (Cfg, GPIO_LOW_VALUE);
  gBS->Stall (20000);
  Tlmm->GpioOut (Cfg, GPIO_HIGH_VALUE);
  gBS->Stall (100000);

  DEBUG ((EFI_D_INFO, "msm8998Dxe: touch power rails on (85/86 high, 89 pulsed)\n"));
}

VOID
InitPeripherals (
  IN VOID
  )
{
  //This mainly works.
  EFI_STATUS            Status;

  Status = gCpu->SetMemoryAttributes (gCpu, 0xa1a10000, 0x200000,
                  EFI_MEMORY_UC | EFI_MEMORY_XP);
  ASSERT_EFI_ERROR (Status);
  Status = gCpu->SetMemoryAttributes (gCpu, 0x9d400000, 0x2400000,
                  EFI_MEMORY_WC | EFI_MEMORY_XP);
  ASSERT_EFI_ERROR (Status);
}

/**
  Notification function of the event defined as belonging to the
  EFI_END_OF_DXE_EVENT_GROUP_GUID event group that was created in
  the entry point of the driver.

  This function is called when an event belonging to the
  EFI_END_OF_DXE_EVENT_GROUP_GUID event group is signalled. Such an
  event is signalled once at the end of the dispatching of all
  drivers (end of the so called DXE phase).

  @param[in]  Event    Event declared in the entry point of the driver whose
                       notification function is being invoked.
  @param[in]  Context  NULL
**/
STATIC
VOID
OnEndOfDxe (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  TouchPowerOn ();
}

EFI_STATUS
EFIAPI
msm8998EntryPoint (
  IN EFI_HANDLE         ImageHandle,
  IN EFI_SYSTEM_TABLE   *SystemTable
  )
{
  EFI_STATUS            Status;
  EFI_EVENT             EndOfDxeEvent;

  Status = gBS->LocateProtocol (&gEfiCpuArchProtocolGuid, NULL, (VOID **)&gCpu);
  ASSERT_EFI_ERROR(Status);

  InitPeripherals ();

  TouchPowerOn ();

  //
  // Create an event belonging to the "gEfiEndOfDxeEventGroupGuid" group.
  // The "OnEndOfDxe()" function is declared as the call back function.
  // It will be called at the end of the DXE phase when an event of the
  // same group is signalled to inform about the end of the DXE phase.
  // Install the INSTALL_FDT_PROTOCOL protocol.
  //
  Status = gBS->CreateEventEx (
                  EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  OnEndOfDxe,
                  NULL,
                  &gEfiEndOfDxeEventGroupGuid,
                  &EndOfDxeEvent
                  );
  return Status;
}
