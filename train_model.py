import random
import joblib
from sklearn.tree import DecisionTreeClassifier
from pathlib import Path
random.seed(42)
X=[]; y=[]
for _ in range(20000):
    h=random.randint(30,180); o=random.randint(70,100)
    X.append([h,o]); y.append('Normal reading pattern' if 60<=h<=100 and o>=95 else 'Abnormal reading pattern')
model=DecisionTreeClassifier(random_state=42).fit(X,y)
joblib.dump(model,Path(__file__).with_name('model.joblib'))
print('Synthetic demonstration model saved')
