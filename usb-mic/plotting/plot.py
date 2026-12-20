import matplotlib.pyplot as plt
import numpy as np

values = np.fromfile("audio.raw", dtype=np.int32)

plt.plot(values)
plt.xlabel('sample')
plt.ylabel('int32_t value')
plt.tight_layout()
plt.savefig('plot.png', dpi=300)
