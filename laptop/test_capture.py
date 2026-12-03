import sys,time
import requests
import numpy as np
import cv2

# ทดสอบ cam1: ดึงรูปทุก5วิ บอกขนาด+เวลา  ไม่เก็บรูป (ลบทันที)
# python test_capture.py 192.168.1.50
ip=sys.argv[1] if len(sys.argv)>1 else "192.168.1.50"
ok=fail=0
while True:
    t=time.time()
    try:
        b=requests.get(f"http://{ip}/capture",timeout=5).content
        img=cv2.imdecode(np.frombuffer(b,np.uint8),cv2.IMREAD_COLOR)
        ok+=1
        print(f"{time.strftime('%H:%M:%S')} {img.shape} {len(b)//1024}KB {round(time.time()-t,2)}s  {ok=} {fail=}")
        # cv2.imshow("cam1",img);cv2.waitKey(1)   # <- อยากดูภาพเปิดบรรทัดนี้
    except Exception as e:
        fail+=1
        print(f"{time.strftime('%H:%M:%S')} fail {e}  {ok=} {fail=}")
    time.sleep(max(0,5-(time.time()-t)))
