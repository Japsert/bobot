import matplotlib.pyplot as plt

values = []
with open('audio.raw') as f:
    for line in f:
        try:
            line_values = line.split()
            values += [int(line_value) for line_value in line_values]
        except:
            pass

plt.plot(values)
plt.xlabel('sample')
plt.ylabel('int32_t value')
plt.tight_layout()
plt.savefig('plot.png', dpi=300)
