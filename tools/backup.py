"""Read the original device twice without rebooting into the application."""
import hashlib
import io
import struct
import json
from pathlib import Path
import esptool
from esptool.bin_image import ESP32FirmwareImage
from serial.tools.list_ports import comports

SIZE=4*1024*1024
root=Path("local/factory")
def check(ok,reason):
    if not ok:
        raise RuntimeError(reason)

def verify(data):
    check(len(data)==SIZE,"Flash size mismatch")
    def image(offset,size):
        img=ESP32FirmwareImage(io.BytesIO(data[offset:offset+size]))
        check(img.calculate_checksum()==img.checksum,"Checksum mismatch")
        if img.append_digest:
            check(img.stored_digest==img.calc_digest,"Digest mismatch")
        print(f"Valid image at {offset:#x}, {len(img.segments)} segments")
    image(0x1000,0x7000)
    table=data[0x8000:0x9000]
    apps=0
    for i in range(0,0xc00,32):
        row=table[i:i+32]
        magic,typ,sub,offset,size=struct.unpack_from("<HBBII",row)
        if magic==0xffff:
            break
        if magic==0xebeb:
            check(hashlib.md5(table[:i]).digest()==row[16:],"Partition table digest mismatch")
            break
        check(magic==0x50aa and 0x9000<=offset<offset+size<=SIZE,"Bad partition")
        print(f"Partition {typ}/{sub} at {offset:#x} size {size:#x}")
        if typ==0 and data[offset]==0xe9:
            image(offset,size)
            apps+=1
    check(apps>0,"No app image")

def backup():
    check(any(x.device=='COM3' and (x.vid,x.pid,x.serial_number)==(0x1a86,0x55d3,Path('local/usb-serial.txt').read_text().strip()) for x in comports()),'Unexpected USB device')
    root.mkdir(parents=True,exist_ok=True)
    check(not any(root.iterdir()),'Preserving previous backup')
    with esptool.ESP32ROM('COM3',115200) as chip:
        chip.connect(attempts=3)
        check(not chip.secure_download_mode and chip.read_reg(chip.CHIP_DETECT_MAGIC_REG_ADDR)==chip.MAGIC_VALUE,'Unexpected ESP32')
        desc=chip.get_chip_description()
        check('D0WD' in desc and 'v3.1' in desc,'Unexpected revision')
        check(not chip.get_secure_boot_enabled() and not chip.get_flash_encryption_enabled(),'Security settings require manual review')
        target=bytes(chip.read_mac()).hex()
        stub=chip.run_stub()
        stub.change_baud(921600)
        stub.FLASH_SECTOR_SIZE=1024
        flash_id=stub.flash_id()
        print(f"Flash ID {flash_id:#x}")
        check((flash_id>>16)&255==22,'Unexpected flash size')
        stub.flash_set_parameters(SIZE)
        for n in (1,2):
            print(f"Read {n} started")
            data=b"".join(stub.read_flash(i, 32768) for i in range(0,SIZE,32768))
            with (root/f"original-{n}.bin").open('xb') as f:
                f.write(data)
            print(f"Read {n} complete")
        data=(root/'original-1.bin').read_bytes()
        check(data==(root/'original-2.bin').read_bytes(),"Copies differ")
        check(hashlib.md5(data).hexdigest()==stub.flash_md5sum(0,SIZE),'Device digest mismatch')
        digest=hashlib.sha256(data).hexdigest()
        print("Matching reads and device digest. SHA256",digest)
        verify(data)
        (root/'verified.json').write_text(json.dumps(dict(target=target,sha256=digest,flash_id=flash_id),indent=2))
        print("PASS: backup verified")

if __name__=='__main__':
    backup()
