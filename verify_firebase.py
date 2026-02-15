import urllib.request
import urllib.error
import json

url = "https://smart-classroom-45264-default-rtdb.asia-southeast1.firebasedatabase.app/users.json?shallow=true"

print(f"Checking connection to: {url}")

try:
    with urllib.request.urlopen(url) as response:
        print(f"Status Code: {response.getcode()}")
        data = response.read().decode('utf-8')
        print(f"Response Data: {data}")
        print("SUCCESS: Database is reachable and readable.")
except urllib.error.HTTPError as e:
    print(f"HTTP Error: {e.code} - {e.reason}")
    if e.code == 401 or e.code == 403:
        print("FAILURE: Permission denied. Security rules usually need to be updated to allow read/write.")
    else:
        print("FAILURE: database connection failed.")
except urllib.error.URLError as e:
    print(f"URL Error: {e.reason}")
    print("FAILURE: Could not reach the server (Check DNS/Network).")
except Exception as e:
    print(f"Error: {e}")
