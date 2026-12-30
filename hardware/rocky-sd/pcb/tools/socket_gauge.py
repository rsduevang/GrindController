"""Printable 1:1 socket-spacing check; does not establish a GPIO pinout."""
from pathlib import Path
from reportlab.pdfgen import canvas
from reportlab.lib.units import mm
from reportlab.lib.colors import HexColor

OUT=Path(__file__).resolve().parents[1]/'fit-check'
OUT.mkdir(exist_ok=True)
pdf=OUT/'socket-fit.pdf'
c=canvas.Canvas(str(pdf),pagesize=(210*mm,297*mm))
c.setTitle('GrindController - ESP socket spacing - actual size')
c.setFillColor(HexColor('#17334a'));c.setFont('Helvetica-Bold',18)
c.drawString(18*mm,278*mm,'ESP socket fit check')
c.setFont('Helvetica',10)
for y,text in [(268,'Print A4 at 100% / Actual size. Disable Fit to page.'),(262,'Check the 100 mm ruler first. Boards must be unpowered.'),(256,'Dots show header hole centers, not GPIO assignments.')]:c.drawString(18*mm,y*mm,text)

def template(letter,title,n,spacing,base):
    x=30;length=(n-1)*2.54
    c.setFillColor(HexColor('#17334a'));c.setFont('Helvetica-Bold',12)
    c.drawString(18*mm,(base+spacing+13)*mm,letter+'   '+title)
    c.setStrokeColor(HexColor('#216f86'));c.setLineWidth(.3)
    for y in [base,base+spacing]:
        c.line((x-2)*mm,y*mm,(x+length+2)*mm,y*mm)
        for i in range(n):c.circle((x+i*2.54)*mm,y*mm,.5*mm,stroke=1,fill=0)
    c.setFont('Helvetica',9);c.setFillColor(HexColor('#17334a'))
    c.drawString(102*mm,(base+spacing/2+2)*mm,f'{n} holes per row, 2.54 mm pitch')
    c.drawString(102*mm,(base+spacing/2-4)*mm,f'Row centers: {spacing:.2f} mm')
    c.drawString(18*mm,(base-7)*mm,'Fits actual board:  YES [  ]   NO [  ]')

template('A','S3 spacing candidate 1',22,22.86,214)
template('B','S3 spacing candidate 2',22,25.4,145)
template('C','C3 spacing candidate',8,15.24,91)
c.setFillColor(HexColor('#17334a'));c.setFont('Helvetica-Bold',10)
c.drawString(18*mm,64*mm,'Calibration ruler: exactly 100 mm between end marks')
c.setStrokeColor(HexColor('#17334a'));c.line(30*mm,53*mm,130*mm,53*mm)
for i in range(11):
    x=30+i*10;c.line(x*mm,50*mm,x*mm,(57 if i%5==0 else 55)*mm)
    c.setFont('Helvetica',8);c.drawCentredString(x*mm,46*mm,str(i*10))
c.setFont('Helvetica',9)
for y,text in [(33,'Record which S3 template fits and whether C3 template C fits.'),(27,'Do not order sockets/PCBs from pin count alone. Actual row spacing,'),(22,'board underside clearance and physical pin labels must also match.'),(15,'A0 fit aid only - not a drilling template or fabrication release.')]:c.drawString(18*mm,y*mm,text)
c.save()
print(pdf)
