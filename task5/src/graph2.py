import pandas as pd
import matplotlib.pyplot as plt

# Читаем файл с разделителем \t или пробелы (sep='\s+' значит "любое количество пробелов")
df = pd.read_csv("pf2.txt", sep='\s+', engine='python')

# Преобразуем столбцы в числа (на всякий случай)
df["Iter"] = pd.to_numeric(df["Iter"])
df["Latency_ns"] = pd.to_numeric(df["Latency_ns"])

# Строим график
plt.plot(df["Iter"].to_numpy(), df["Latency_ns"].to_numpy(), marker='o')
plt.xlabel("Iteration")
plt.ylabel("Latency (ns)")
plt.title("Latency vs Iteration")
plt.grid(True)
plt.show()
