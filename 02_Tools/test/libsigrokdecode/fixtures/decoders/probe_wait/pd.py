import ast
import sigrokdecode as srd


class Decoder(srd.Decoder):
    api_version = 3
    id = 'probe_wait'
    name = 'probe_wait'
    longname = 'wait() probe'
    desc = 'Annotates the result of each planned wait() call.'
    license = 'gplv2+'
    inputs = ['logic']
    outputs = []
    tags = ['Debug/trace']
    channels = (
        {'id': 'a', 'name': 'A', 'desc': 'Channel A'},
    )
    optional_channels = (
        {'id': 'b', 'name': 'B', 'desc': 'Channel B'},
        {'id': 'c', 'name': 'C', 'desc': 'Channel C'},
    )
    options = (
        {'id': 'plan', 'desc': 'Hex-encoded Python literal list of wait() arguments',
         'default': '[]'},
        {'id': 'at_eof', 'desc': 'What to do after the plan', 'default': 'catch',
         'values': ('catch', 'raise', 'return')},
    )
    annotations = (
        ('result', 'wait() result'),
        ('eof', 'End of input'),
    )

    def reset(self):
        pass

    def start(self):
        self.out_ann = self.register(srd.OUTPUT_ANN)

    def note(self, cls, text):
        self.put(self.samplenum, self.samplenum, self.out_ann, [cls, [text]])

    def decode(self):
        for conds in ast.literal_eval(bytes.fromhex(self.options['plan']).decode()):
            pins = self.wait() if conds is None else self.wait(conds)
            self.note(0, '%d %s %s' % (self.samplenum, self.matched, pins))
        mode = self.options['at_eof']
        if mode == 'return':
            return
        try:
            while True:
                self.wait({0: 'e'})
        except EOFError:
            self.note(1, 'EOF %d' % self.samplenum)
            if mode == 'raise':
                raise
