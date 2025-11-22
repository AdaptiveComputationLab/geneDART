import pandas as pd
import matplotlib.pyplot as plt
import sys

fname1 = sys.argv[1]
fname2 = sys.argv[2]
key = sys.argv[3]
value = sys.argv[4]

df1 = pd.read_csv(fname1)
df2 = pd.read_csv(fname2)

data1 = {}
data2 = {}

key_list = list(df1[key].values)
value_list = list(df1[value].values)
for i in range(len(key_list)):
    data1[key_list[i]] = value_list[i]
key_list = list(df2[key].values)
value_list = list(df2[value].values)
for i in range(len(key_list)):
    data2[key_list[i]] = value_list[i]

shared_keys = set(data1.keys()).intersection(set(data2.keys()))
x = []
y = []
for key in shared_keys:
    x.append(data1[key])
    y.append(data2[key])

plt.figure()
plt.scatter(x, y)
plt.show()
