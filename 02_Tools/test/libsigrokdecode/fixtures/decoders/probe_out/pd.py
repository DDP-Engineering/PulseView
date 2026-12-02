import threading
import sigrokdecode as srd


class Decoder(srd.Decoder):
    api_version = 3
    id = 'probe_out'
    name = 'probe_out'
    longname = 'Output probe'
    desc = 'Emits every output type for the engine tests.'
    license = 'gplv2+'
    inputs = ['logic']
    outputs = ['probe']
    tags = ['Debug/trace']
    channels = (
        {'id': 'd', 'name': 'D', 'desc': 'Data'},
    )
    options = (
        {'id': 'stop_after', 'desc': 'Return from decode() at this sample (0: never)',
         'default': 0},
    )
    annotations = (
        ('info', 'Info'),
        ('event', 'Event'),
    )
    binary = (
        ('blob', 'Blob'),
    )
    logic_output_channels = (
        ('lo0', 'Logic out 0'),
    )

    def reset(self):
        self.flushes = 0

    def start(self):
        self.flushes = 0
        self.main_thread = threading.get_ident()
        reg = self.register
        self.ids = [
            reg(srd.OUTPUT_ANN), reg(srd.OUTPUT_ANN), reg(srd.OUTPUT_ANN, proto_id='other'),
            reg(srd.OUTPUT_PYTHON), reg(srd.OUTPUT_BINARY), reg(srd.OUTPUT_LOGIC),
            reg(srd.OUTPUT_META, meta=(int, 'Count', 'Edge count')),
            reg(srd.OUTPUT_META, meta=(int, 'Count', 'Edge count')),
            reg(srd.OUTPUT_META, meta=(float, 'Ratio', 'A ratio')),
            reg(srd.OUTPUT_META, meta=(int, 'Count', 'Other description')),
        ]
        self.out_ann, self.out_py, self.out_bin, self.out_logic, self.out_int, \
            self.out_float = (self.ids[i] for i in (0, 3, 4, 5, 6, 8))
        try:
            reg(srd.OUTPUT_META, meta=(str, 'Name', 'A string'))
            self.bad_meta = 'accepted'
        except TypeError as e:
            self.bad_meta = 'TypeError: %s' % e

    def note(self, ss, es, text, cls=0):
        self.put(ss, es, self.out_ann, [cls, [text]])

    def attempt(self, label, *args):
        try:
            self.put(*args)
            self.note(0, 0, '%s returned' % label)
        except Exception as e:
            self.note(0, 0, '%s raised %s' % (label, type(e).__name__))

    def decode(self):
        self.note(0, 0, 'ids %s' % self.ids)
        self.note(0, 0, 'meta str %s' % self.bad_meta)
        self.note(0, 0, 'constants %d %d %d %d %d %d' % (
            srd.OUTPUT_ANN, srd.OUTPUT_PYTHON, srd.OUTPUT_BINARY, srd.OUTPUT_LOGIC,
            srd.OUTPUT_META, srd.SRD_CONF_SAMPLERATE))
        self.note(0, 0, 'methods %s' % all(callable(getattr(self, m)) for m in
                                           ('put', 'register', 'wait', 'has_channel')))
        self.note(0, 0, 'has_channel %s' % self.has_channel(0))
        try:
            self.has_channel(1)
        except IndexError as e:
            self.note(0, 0, 'has_channel 1 IndexError: %s' % e)
        self.note(0, 0, 'worker thread %s' % (threading.get_ident() != self.main_thread))
        self.wait({0: 'r'})
        ss = self.samplenum
        self.note(ss, ss + 1, 'edge', cls=1)
        self.put(ss, ss + 1, self.out_py, ['EDGE', ss])
        self.put(ss, ss + 2, self.out_bin, [0, b'\x01\x02'])
        self.put(ss, ss + 4, self.out_logic, [0, b'\x01'])
        self.put(ss, ss + 1, self.out_int, 7)
        self.put(ss, ss + 1, self.out_float, 0.5)
        self.attempt('ann class 5', ss, ss, self.out_ann, [5, ['bad class']])
        self.attempt('ann text int', ss, ss, self.out_ann, [0, [1]])
        self.attempt('binary str', ss, ss, self.out_bin, [0, 'text'])
        self.attempt('logic empty range', ss, ss, self.out_logic, [0, b'\x01'])
        self.attempt('meta str', ss, ss, self.out_int, 'seven')
        self.attempt('unknown id', ss, ss, 99, [0, ['x']])
        stop = self.options['stop_after']
        while True:
            self.wait({0: 'e'})
            if stop and self.samplenum >= stop:
                self.note(self.samplenum, self.samplenum, 'returning')
                return

    def flush(self):
        self.flushes += 1
        self.note(0, 0, 'flush %d' % self.flushes)
