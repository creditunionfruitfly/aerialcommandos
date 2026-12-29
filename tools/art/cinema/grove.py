"""Lantern-lit shuttle stop in a private citrus grove."""
from stage import *
import coach
import orchard
import shower
import trainee
import company
import rails

ST=rails.GROVE


def ground():
    g=Mesh("Rain-wet turnout")
    g.box("Soil",(0,0,-.168),(70,68,.281))
    g.box("Wet road",(-.813,-.54,-.079),(10.771,56,.148))
    for i in range(11):
        g.box("Road paint",(-2.586,-17+i*3.8,-.003),(.079,1.82,.006))
    g.build()


def lighting():
    sky("193653",.357,1009,1392)
    lamp("Storm break",(-8.231,-5.364,11.078),2411,"b5ddff",6.744,(0,0,1))
    lamp("Relay from the porch",(5.085,-5.231,4.437),784,"ffc481",2.041,(2,.283,.812))
    lamp("Step kick",(5.189,4.838,3.111),389,"abd4ed",2.396,(2.16,1.038,1.082))
    lamp("Cloud return",(3.176,-3.145,9.041),865,"789ac8",3.071,(-1.183,1.837,.984))


def build():
    c=collection("05 Grove")
    ground()
    orchard.grove()
    orchard.shelter()
    lighting()
    shower.build()
    trainee.cadet()
    class01=company.Class(1009,1392,ST['seed'])
    for i,p in enumerate(ST['buses']):
        bus=coach.build(i,p)
        class01.seats(bus,i,False)
    company.boarding(class01)
    rails.grove()
    return c
