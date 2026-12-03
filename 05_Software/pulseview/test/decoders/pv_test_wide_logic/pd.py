# PulseView test decoder: puts the 16-bit state 0x1234 on its logic outputs
# W0..W15 for samples 0..99, then consumes the input until it ends.

import sigrokdecode as srd

class Decoder(srd.Decoder):
    api_version = 3
    id = 'pv_test_wide_logic'
    name = 'Wide logic test'
    longname = 'PulseView test: 16 logic outputs'
    desc = 'Emits one 16-channel logic output state, for PulseView tests.'
    license = 'gplv2+'
    inputs = ['logic']
    outputs = []
    tags = ['Debug/trace']
    channels = (
        {'id': 'in', 'name': 'IN', 'desc': 'Any input'},
    )
    annotations = (
        ('note', 'Note'),
    )
    logic_output_channels = tuple(('w%d' % i, 'W%d' % i) for i in range(16))

    def reset(self):
        pass

    def start(self):
        self.out_logic = self.register(srd.OUTPUT_LOGIC)

    def decode(self):
        self.wait()
        self.put(0, 100, self.out_logic, [0, bytes([0x34, 0x12])])
        while True:
            self.wait({0: 'e'})
