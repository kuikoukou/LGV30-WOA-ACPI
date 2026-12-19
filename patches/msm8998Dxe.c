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

#include "msm8998Dxe.h"

EFI_CPU_ARCH_PROTOCOL     *gCpu;

/*
 * LG V30 (joan) touch power sequencing via TLMM CSRs.
 *
 * STM FTM4 panel: VDD_EN = GPIO 85, VIO_EN = GPIO 86, RESET = GPIO 89.
 * Without these rails the controller never ACKs on I2C, so Windows sees a
 * dead bus (all reads 0x00). Left driven here so the state survives into
 * the OS, since nothing on the Windows side owns these pins.
 *
 * TLMM per-pin stride is 0x1000: +0x0 CFG (pull[1:0], func[5:2], drv[8:6],
 * OE=bit9), +0x4 IN_OUT (bit0 = level read, bit1 = level drive).
 */
#define TLMM_BASE          0x03400000UL
#define TLMM_CFG(pin)      (TLMM_BASE + 0x1000UL * (pin) + 0x0)
#define TLMM_INOUT(pin)    (TLMM_BASE + 0x1000UL * (pin) + 0x4)
#define TLMM_CFG_GPIO_OUT  0x00000200UL   /* func 0, no pull, OE=1 */

STATIC
VOID
TlmmPinOut (
  IN UINT32  Pin,
  IN UINT32  Level
  )
{
  UINT32  Val;

  MmioWrite32 (TLMM_CFG (Pin), TLMM_CFG_GPIO_OUT);

  Val = MmioRead32 (TLMM_INOUT (Pin));
  if (Level != 0) {
    Val |= 0x2;
  } else {
    Val &= ~0x2UL;
  }
  MmioWrite32 (TLMM_INOUT (Pin), Val);
}

VOID
TouchPowerOn (
  IN VOID
  )
{
  /* VDD_EN and VIO_EN high */
  TlmmPinOut (85, 1);
  TlmmPinOut (86, 1);
  gBS->Stall (5000);

  /* RESET low -> high */
  TlmmPinOut (89, 0);
  gBS->Stall (20000);
  TlmmPinOut (89, 1);
  gBS->Stall (100000);

  DEBUG ((
    EFI_D_INFO,
    "msm8998Dxe: touch rails on (85/86 high, 89 pulsed), CFG85=%08x IN85=%08x\n",
    MmioRead32 (TLMM_CFG (85)),
    MmioRead32 (TLMM_INOUT (85))
    ));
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
