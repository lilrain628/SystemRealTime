import matplotlib.pyplot as plt
import pandas as pd
df = pd.read_csv("pf.txt", sep=r"\s+", engine="python")
plt.figure()
plt.plot(df["Iter"], df["Latency_ns"])
plt.xlabel("Iteration")
plt.ylabel("Latency (ns)")
plt.title("Memory Access Latency with Page Faults")
plt.grid(True)
plt.show()
