import ast
import sigrokdecode as srd


class Decoder(srd.Decoder):
    api_version = 3
    id = 'probe_usb_packet'
    name = 'probe_usb_packet'
    longname = 'usb_packet probe'
    desc = 'Publishes scripted usb_packet PACKET items.'
    license = 'gplv2+'
    inputs = ['logic']
    outputs = ['usb_packet']
    tags = ['Debug/trace']
    channels = (
        {'id': 'a', 'name': 'A', 'desc': 'One packet per rising edge'},
    )
    options = (
        {'id': 'script', 'desc': 'Hex-encoded Python literal list of [category, name, info]',
         'default': '[]'},
    )

    def reset(self):
        pass

    def start(self):
        self.out_python = self.register(srd.OUTPUT_PYTHON)

    def decode(self):
        for packet in ast.literal_eval(bytes.fromhex(self.options['script']).decode()):
            self.wait({0: 'r'})
            ss = self.samplenum
            self.wait({0: 'f'})
            self.put(ss, self.samplenum, self.out_python, ['PACKET', packet])
        while True:
            self.wait({0: 'e'})
