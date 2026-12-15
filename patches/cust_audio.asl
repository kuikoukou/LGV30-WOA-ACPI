//
// This file contains the audio peripheral ACPI device definitions for LG V30 (joan).
//
// 底部外放功放：NXP TFA9872
//   控制总线：i2c@c1b5000 (BLSP2 QUP5) -> \_SB.I2C7，7 位地址 0x34，400 kHz
//   音频总线：TERT_MI2S_RX（由 ADSP / QAL 侧路由）
//   固件    ：/vendor/firmware/Tfa9872.cnt（15,877 字节）
//

Device (TFA9)
{
		Name (_HID, "NXP9872")  // _HID: Hardware ID
		Alias (\_SB.PSUB, _SUB)
		Name (_DEP, Package (One)  // _DEP: Dependencies
            {
                \_SB.I2C7
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Return (0x0F)
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (RBUF, ResourceTemplate ()
                {
                    I2cSerialBusV2 (0x0034, ControllerInitiated, 0x00061A80,
                        AddressingMode7Bit, "\\_SB.I2C7",
                        0x00, ResourceConsumer, , Exclusive,
                        )
                })
                Return (RBUF) /* \_SB_.TFA9._CRS.RBUF */
            }
        }
