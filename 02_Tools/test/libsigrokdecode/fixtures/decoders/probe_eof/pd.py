import time
import sigrokdecode as srd


class Decoder(srd.Decoder):
    api_version = 3
    id = 'probe_eof'
    name = 'probe_eof'
    longname = 'EOF and exception probe'
    desc = 'Annotates EOF handling, flush() calls and exceptions it raises.'
    license = 'gplv2+'
    inputs = ['logic']
    outputs = []
    tags = ['Debug/trace']
    channels = (
        {'id': 'a', 'name': 'A', 'desc': 'Channel A'},
    )
    options = (
        {'id': 'eof_delay_ms', 'desc': 'Sleep in the EOF handler before annotating',
         'default': 0},
        {'id': 'raise_in', 'desc': 'Method that raises ValueError on its first call',
         'default': 'none', 'values': ('none', 'metadata', 'flush', 'reset')},
    )
    annotations = (
        ('event', 'Event'),
    )

    def __init__(self):
        self.raised = False
        self.flushes = 0
        self.resets = 0

    def maybe_raise(self, method):
        if self.options['raise_in'] == method and not self.raised:
            self.raised = True
            raise ValueError('probe %s failed' % method)

    def reset(self):
        self.resets += 1
        self.maybe_raise('reset')

    def metadata(self, key, value):
        self.maybe_raise('metadata')

    def start(self):
        self.out_ann = self.register(srd.OUTPUT_ANN)
        self.note('start %d' % self.resets)

    def note(self, text):
        self.put(0, 0, self.out_ann, [0, [text]])

    def decode(self):
        try:
            while True:
                self.wait({0: 'e'})
        except EOFError:
            time.sleep(self.options['eof_delay_ms'] / 1000)
            self.note('eof handled')

    def flush(self):
        self.flushes += 1
        self.note('flush %d' % self.flushes)
        self.maybe_raise('flush')
