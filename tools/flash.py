"""Install on the backed-up board. Later updates only replace the application."""
import json
import hashlib
import os
import sys
from pathlib import Path
import esptool
from serial.tools.list_ports import comports
from backup import root,check,verify,SIZE
from esptool.bin_image import LoadFirmwareImage

def install():
    check(sys.argv[1:] in (['--initial'],['--app']),"Specify --initial or --app")
    initial=sys.argv[1]=='--initial'
    info=json.loads((root/'verified.json').read_text())
    for n in (1,2):
        data=(root/f'original-{n}.bin').read_bytes()
        check(hashlib.sha256(data).hexdigest()==info['sha256'],'Backup changed')
    verify(data)
    folder=Path(os.environ.get('PLATFORMIO_BUILD_DIR','.pio/build'))/'shop'
    app=folder/'firmware.bin'
    image=LoadFirmwareImage('esp32',str(app))
    check(image.stored_digest==image.calc_digest and image.checksum==image.calculate_checksum() and app.stat().st_size<=0x300000,'Invalid app')
    args=['--chip','esp32','-b','460800','write_flash','--compress']
    if initial:
        blank=Path('local/empty-nvs.bin')
        blank.write_bytes(b'\xff'*0x5000)
        boot=Path(os.environ.get('PLATFORMIO_CORE_DIR',Path.home()/'.platformio'))/'packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin'
        args+=['0x1000',str(folder/'bootloader.bin'),'0x8000',str(folder/'partitions.bin'),
               '0x9000',str(blank),'0xe000',str(boot)]
    args+=['0x10000',str(app)]
    check(any(x.device=='COM3' and (x.vid,x.pid)==(0x1a86,0x55d3) for x in comports()),'Unexpected port')
    with esptool.ESP32ROM('COM3',115200) as chip:
        chip.connect(attempts=3)
        check(chip.read_reg(chip.CHIP_DETECT_MAGIC_REG_ADDR)==chip.MAGIC_VALUE and bytes(chip.read_mac()).hex()==info['target'],'Wrong device')
        check(not chip.get_secure_boot_enabled() and not chip.get_flash_encryption_enabled(),'Security settings changed')
        chip.flash_spi_attach(0)
        chip.flash_set_parameters(SIZE)
        check(chip.flash_id()==info['flash_id'],'Flash mismatch')
        if initial:
            check(chip.flash_md5sum(0,SIZE)==hashlib.md5(data).hexdigest(),'Flash differs from original')
        else:
            table=(folder/'partitions.bin').read_bytes()
            check(chip.flash_md5sum(0x8000,len(table))==hashlib.md5(table).hexdigest(),'Partition layout mismatch')
        esptool.main(args,esp=chip)
    print("Installation complete")

if __name__=='__main__':
    install()
