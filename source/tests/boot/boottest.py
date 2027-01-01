#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      boottest.py
#       Purpose :   Starts Lisp in the PC's emulator, uses it, and reads what it says from its picture.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       boottest.py <part> ...      lisp, windows, files, boots, bands or repeat ; "make -j4 test" does them all at once
#
#       Each part has an emulator of its own, with its own storage in build/test, so its own copy of the disk. It is
#       only run for a number of frames, and stopped while it is typed at and read. So it doesn't matter how fast the
#       PC is, and it is the same each time.
#
#       What the characters look like isn't kept here. Lisp is asked to print them all, and they are read from that.
#
# *******************************************************************************************
# *******************************************************************************************

import hashlib,os,shutil,socket,subprocess,sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE,"..","..","..")
sys.path.insert(0,os.path.join(HERE,"..","..","scripts"))
sys.dont_write_bytecode = True
import control,machine

FIRST_X,FIRST_Y,WIDTH,HEIGHT,PITCH = 2,2,8,12,14                                # Characters in a full size window
COLUMNS,ROWS = 95,66
STARTS = 600                                                                    # Frames, until it asks for the time
checks = failures = 0

def Check(what,got,expected):
    global checks,failures
    checks += 1
    if expected in got: print("  ok   {0}".format(what));return
    failures += 1
    print("  FAIL {0} : expected {1!r}, got\n{2}".format(what,expected,"\n".join("       " + t for t in got.split("\n") if t.strip())))

def FreePort():
    with socket.socket() as s:
        s.bind(("localhost",0))
        return s.getsockname()[1]

class Lisp:
    def __init__(self,name,date = "none"):
        self.storage = os.path.join(ROOT,"build","test","boot-" + name)
        os.makedirs(self.storage,exist_ok = True)
        image = os.path.join(self.storage,"cadr","disk-sys-100-0.img")          # The last test's
        if os.path.exists(image): os.remove(image)
        port = FreePort()
        self.log = open(os.path.join(self.storage,"log"),"w")
        self.process = subprocess.Popen([ os.path.join(ROOT,"build","cadr"),"-headless","-disk","-","-speed","0","-date",date,"-control",str(port),"-storage",self.storage ],
                                        stdout = self.log,stderr = self.log)
        for attempt in range(20):
            try: self.link = control.Link("tcp:localhost:{0}".format(port));break
            except (OSError,control.ControlError): control.time.sleep(0.5)
        self.font = {}
        self.link.Command("PAUSE")
        self.link.Command("DISK","0",control.Name("/software/cadr/disk-sys-100-0.img"))
        self.link.Command("RESET")                                              # (So nothing has been written on it, and it is the same each time)

    def Close(self):
        self.link.Close();self.process.terminate();self.process.wait()

    def Run(self,frames):
        self.link.Command("RUN","{0:X}".format(frames))
        control.WaitFrames(self.link,120)

    def Type(self,text,after = 60):
        self.link.Command("TYPE",control.Hex(text.encode("latin-1")))
        while int(self.link.Command("TYPE"),16) != 0: self.Run(20)
        self.Run(after)

    def Key(self,name,after = 30):                                              # Down for 5 frames
        self.link.Command("KEYS","0",control.Hex(bytes([ control.KEYS[name] ])));self.Run(5)
        self.link.Command("KEYS","0");self.Run(after)

    def Picture(self): return machine.ReadLines(self.link,0,963)

    def Cell(self,lines,row,column,at = (0,0)):
        x,y = FIRST_X + at[0] + column * WIDTH,FIRST_Y + at[1] + row * PITCH
        return "".join(l[x:x + WIDTH] for l in lines[y:y + HEIGHT])

    def Start(self,isFirst = True):
        self.Run(STARTS)
        self.Type("12/27/86 14:00\n",120);self.Type("y",240)
        if isFirst: self.LearnFont()

    def LearnFont(self):
        self.Type("(progn (send terminal-io :clear-screen) (loop for i from 33 to 126 do (send terminal-io :tyo i)) nil)\n",120)
        lines = self.Picture()
        self.font = { self.Cell(lines,0,i):chr(33 + i) for i in range(94) }
        self.font["0" * (WIDTH * HEIGHT)] = " "

    def Text(self):                                                             # Windows' borders aren't all as thick
        lines = self.Picture()
        texts = [ self.TextAt(lines,(x,y)) for x in range(3) for y in range(3) ]
        return min(texts,key = lambda t: t.count("?"))

    def TextAt(self,lines,at):
        return "\n".join("".join(self.font.get(self.Cell(lines,r,c,at),"?") for c in range(COLUMNS)).rstrip() for r in range(ROWS)).rstrip()

    def Shows(self,text,isInverse = False):                                                       # Is it anywhere, on one line ? Not only in rows
        shapes = { c:cell for cell,c in self.font.items() }
        rows = [ "".join(shapes[c][i * WIDTH:(i + 1) * WIDTH] for c in text) for i in range(HEIGHT) ]
        full = max(range(HEIGHT),key = lambda i: rows[i].count("1"))
        lines = self.Picture()
        if isInverse: lines = [ l.translate({ 48:"1",49:"0" }) for l in lines ]
        for y in range(full,len(lines) - HEIGHT + full):
            x = lines[y].find(rows[full])
            while x >= 0:
                if all(lines[y - full + i][x:].startswith(rows[i]) for i in range(HEIGHT)): return True
                x = lines[y].find(rows[full],x + 1)
        return False

    def Evaluate(self,form,after = 120):
        self.Type("(send terminal-io :clear-screen)\n",60)
        self.Type(form + "\n",after)
        return self.Text()

def TestLisp():
    l = Lisp("lisp")
    l.Start()
    Check("94 different characters",str(len(l.font)),"95")
    Check("bignums",l.Evaluate("(* 12345678901234567890 98765432109876543210)"),"1219326311370217952237463801111263526900")
    l.Type("(defun fact (n) (if (= n 0) 1 (* n (fact (1- n)))))\n")
    Check("a function",l.Evaluate("(fact 40)"),"815915283247897734345611269596115894272000000000")
    l.Type("(compile 'fact)\n",300)
    Check("compiled",l.Evaluate("(list (typep #'fact 'compiled-function) (fact 20))"),"(T 2432902008176640000)")
    Check("floating point",l.Evaluate("(list (sqrt 2.0) (sin 1.0) (exp 1.0) (// 1.0 3.0))"),"(1.41421")
    Check("rationals",l.Evaluate("(+ 1\\3 1\\4)"),"7\\12")
    Check("strings",l.Evaluate('(string-upcase (string-append "lisp " "machine"))'),'"LISP MACHINE"')
    Check("sorting",l.Evaluate("(sort (list 5 3 9 1 7) #'<)"),"(1 3 5 7 9)")
    Check("arrays",l.Evaluate("(let ((a (make-array 1000))) (dotimes (i 1000) (aset i a i)) (loop for i below 1000 sum (aref a i)))",900),"499500")
    l.Type("(defflavor boat (x) () :settable-instance-variables)\n(defmethod (boat :go) (n) (incf x n))\n(compile '(:method boat :go))\n",300)
    Check("flavors",l.Evaluate("(send (make-instance 'boat :x 5) :go 7)",300),"\n12")
    Check("an error",l.Evaluate("(car 5)",300),"The argument to CAR, 5, was of the wrong type.")
    l.Type("n",120)
    l.Key("f4",120)                                                             # Abort
    Check("and back",l.Evaluate("(+ 40 2)"),"42")
    Check("time goes on",l.Evaluate("(let ((a (time))) (process-sleep 120) (list 2 (< 118 (time-difference (time) a) 130)))",300),"(2 T)")
    Check("the microcode",l.Evaluate("%microcode-version-number"),"323")
    l.Close()

def TestWindows():
    l = Lisp("windows")
    l.Start()
    l.Key("f2",10);l.Key("e",300)                                               # System E
    Check("Zmacs",str(l.Shows("ZMACS (LISP) *Buffer-1*")),"True")
    l.Type("(defun square (x)\n (* x x))\n\n(square 12)")
    Check("typing in it",str(l.Shows("(defun square (x)") and l.Shows(" (* x x))") and l.Shows("square 12)")),"True")
    l.Type("\x01\x0bThe end",30)                                                # Ctrl-A, Ctrl-K
    Check("its commands",str(l.Shows("The end") and not l.Shows("square 12)")),"True")
    l.Key("f2",10);l.Key("l",200)
    machine.PointAt(l.link,10,10,timeout = 0)
    l.Run(120)
    for x,y in ((400,400),(100,700),(700,60)):
        l.link.Command("POINT","{0:X}".format(x),"{0:X}".format(y),"0");l.Run(120)
        at = machine.Where(l.link)
        Check("the mouse at {0},{1}".format(x,y),str(abs(at[0] - x) <= 1 and abs(at[1] - y) <= 1),"True")
    for n in range(2):
        l.link.Command("MOUSE","0","0","2");l.Run(5)                            # Right, twice
        l.link.Command("MOUSE","0","0","0");l.Run(5)
    l.Run(200)
    Check("the System Menu",str(l.Shows("View or change the attributes",True)),"True")
    control.SavePNG(os.path.join(l.storage,"menu.png"),control.Picture(l.link))
    l.Close()

def TestFiles():                                                                # (In Lisp a / is typed twice)
    l = Lisp("files","1986-12-27T14:00")
    where = os.path.join(l.storage,"software","cadr","files")
    shutil.rmtree(where,ignore_errors = True);os.makedirs(where)
    big = "".join("line {0} of a big file\n".format(i) for i in range(4000))
    with open(os.path.join(where,"big.text"),"w") as f: f.write(big)
    def Read(name):
        try:
            with open(os.path.join(where,*name.split("/")),"rb") as f: return f.read()
        except OSError: return b"(It isn't there)"
    l.Run(900);l.LearnFont()                                                    # It doesn't ask for the time
    Check("the time",l.Evaluate("(time:print-current-time)"),"12/27/86 14:00:")
    l.Type("(login 'lispm t)\n",300)
    Check("who is there",l.Evaluate('(chaos:hostat "OZ")',900),"MIT-OZ")
    l.Type('(fs:create-directory "OZ://work//")\n',300)
    l.Type('(with-open-file (s "OZ://work//fact.lisp" :direction :output) (format s ";;; -*- Mode: LISP; Package: USER -*-~%(defun fact (n) (if (= n 0) 1 (* n (fact (1- n)))))~%"))\n',400)
    Check("written",Read("work/fact.lisp").decode("latin-1"),"USER -*-\n(defun fact (n)")
    Check("compiled",l.Evaluate('(compile-file "OZ://work//fact.lisp")',900),"fact.qfasl")
    Check("loaded",l.Evaluate('(progn (load "OZ://work//fact.qfasl") (list (typep #\'fact \'compiled-function) (fact 20)))',900),"(T 2432902008176640000)")
    l.Type('(defun lines () (with-open-file (s "OZ://big.text") (loop for (line eof) = (multiple-value-list (send s :line-in)) until eof count t)))\n(compile \'lines)\n',600)
    Check("4000 lines",l.Evaluate("(lines)",2400),"\n4000")
    l.Type('(copy-file "OZ://big.text" "OZ://work//copy.text")\n',3000)
    Check("copied",str(Read("work/copy.text") == big.encode()),"True")
    l.Type('(copy-file "OZ://work//fact.qfasl" "OZ://work//copy.qfasl")\n',900)
    Check("binary too",str(Read("work/copy.qfasl") == Read("work/fact.qfasl")),"True")
    l.Type('(rename-file "OZ://work//copy.text" "OZ://work//moved.text")\n',300)
    l.Type('(delete-file "OZ://work//copy.qfasl")\n',300)
    Check("a list",l.Evaluate('(listf "OZ://work//*.*")',400),"moved.text")
    Check("renamed and deleted"," ".join(sorted(os.listdir(os.path.join(where,"work")))),"fact.lisp fact.qfasl moved.text")
    l.Type('(with-open-file (s "OZ://chars" :direction :output) (dotimes (i 256) (send s :tyo i)))\n',300)
    Check("every character",l.Evaluate('(with-open-file (s "OZ://chars") (list (loop for i below 256 count (eql (send s :tyi) i))))',400),"(256)")
    Check("one that isn't there",l.Evaluate('(open "OZ://none.text")',400),"File not found for OZ: /none.text")
    l.Key("f4",120)
    l.Key("f2",10);l.Key("e",300)
    l.Type("\x18\x06",60);l.Type("/work/hello.lisp\n",300)                      # Ctrl-X Ctrl-F
    l.Type("(defun hello () 'hello)\n",60);l.Type("\x18\x13",400)              # Ctrl-X Ctrl-S
    Check("saved by Zmacs",Read("work/hello.lisp").decode("latin-1"),"(defun hello () 'hello)\n")
    control.SavePNG(os.path.join(l.storage,"zmacs.png"),control.Picture(l.link))
    l.Close()

def TestBoots():
    l = Lisp("boots")
    l.Start()
    l.Type("(setq kept 12345)\n")
    l.link.Command("WARM");l.Run(900)
    l.Type("12/27/86 14:00\ny",240)
    Check("after a warm boot it is still there",l.Evaluate("(list 'kept 'is kept)"),"12345)")
    l.link.Command("RESET");l.Start(False)
    Check("after a cold one it isn't",l.Evaluate("(boundp 'kept)"),"NIL")
    l.Close()

def TestBands():
    l = Lisp("bands")
    l.Start()
    l.Type("(setq kept 12345)\n")
    l.Type("(disk-save 3 t)\n",1500)                                            # It starts from it by itself
    l.Start(False)
    Check("a band that was saved starts",l.Evaluate("(list 'kept 'is kept)"),"12345)")
    l.Type("(set-current-band 3)\n",200);l.Type("y",200)
    l.link.Command("RESET");l.Start(False)
    Check("and does after a cold boot",l.Evaluate("(list 'kept 'is kept)"),"12345)")
    l.Close()

def TestRepeat():
    sums = []
    for n in range(2):
        l = Lisp("repeat")
        l.Start();l.Evaluate("(loop for i from 1 to 30 collect (* i i i))")
        sums.append(hashlib.sha256("".join(l.Picture()).encode()).hexdigest() + " " + l.link.Command("REGS"))
        l.Close()
    Check("twice the same",str(sums[0] == sums[1]),"True")

for part in sys.argv[1:]:
    print(part);{ "lisp":TestLisp,"windows":TestWindows,"files":TestFiles,"boots":TestBoots,"bands":TestBands,"repeat":TestRepeat }[part]()
print("{0} checks, {1} failed".format(checks,failures))
sys.exit(failures != 0)
