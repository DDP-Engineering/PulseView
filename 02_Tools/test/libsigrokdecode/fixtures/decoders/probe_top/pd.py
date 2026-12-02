import sigrokdecode as srd


class Decoder(srd.Decoder):
    api_version = 3
    id = 'probe_top'
    name = 'probe_top'
    longname = 'Stacked probe'
    desc = 'Annotates the calls it receives from the decoder below.'
    license = 'gplv2+'
    inputs = ['probe']
    outputs = []
    tags = ['Debug/trace']
    annotations = (
        ('got', 'Received'),
    )

    def __init__(self):
        self.rate = None
        self.flushes = 0

    def reset(self):
        pass

    def metadata(self, key, value):
        if key == srd.SRD_CONF_SAMPLERATE:
            self.rate = value

    def start(self):
        self.out_ann = self.register(srd.OUTPUT_ANN)

    def decode(self, ss, es, data):
        self.put(ss, es, self.out_ann, [0, ['got %r rate %s' % (data, self.rate)]])

    def flush(self):
        self.flushes += 1
        self.put(0, 0, self.out_ann, [0, ['top flush %d' % self.flushes]])
