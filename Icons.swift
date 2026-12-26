import AppKit

// Draw both icons from the same two opposing sliders and inward chevron.
func mark(_ c: CGContext, color: CGColor) {
    c.setStrokeColor(color)
    c.setFillColor(color)
    c.setLineCap(.round)
    c.setLineJoin(.round)
    c.setLineWidth(1.65)
    for (x,y) in [(10.0,6.0),(15.0,14.0)] {
        c.move(to: CGPoint(x:8,y:y))
        c.addLine(to: CGPoint(x:17,y:y))
        c.strokePath()
        c.fillEllipse(in: CGRect(x:x-2.2,y:y-2.2,width:4.4,height:4.4))
    }
    c.move(to: CGPoint(x:5,y:6.5))
    c.addLine(to: CGPoint(x:1.5,y:10))
    c.addLine(to: CGPoint(x:5,y:13.5))
    c.strokePath()
}

func render(_ pixels: Int, dock: Bool, path: String) throws {
    let rgb = CGColorSpaceCreateDeviceRGB()
    let c = CGContext(data:nil,width:pixels,height:pixels,bitsPerComponent:8,bytesPerRow:0,
                      space:rgb,bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
    let scale = CGFloat(pixels)/20
    c.scaleBy(x:scale,y:scale)
    if dock {
        let shape = CGPath(roundedRect:CGRect(x:1.7,y:1.7,width:16.6,height:16.6),cornerWidth:3.9,cornerHeight:3.9,transform:nil)
        c.saveGState()
        c.setShadow(offset:CGSize(width:0,height:-0.25*scale),blur:0.38*scale,color:CGColor(gray:0,alpha:0.32))
        c.addPath(shape)
        c.fillPath()
        c.restoreGState()
        c.addPath(shape)
        c.clip()
        let gradient = CGGradient(colorSpace:rgb, colorComponents:[0.13,0.80,0.94,1, 0.06,0.39,0.91,1, 0.22,0.15,0.70,1],locations:[0,0.56,1],count:3)!
        c.drawLinearGradient(gradient,start:CGPoint(x:4,y:19),end:CGPoint(x:15,y:1),options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
        c.translateBy(x:3.65,y:3.5)
        c.scaleBy(x:0.65,y:0.65)
    }
    mark(c,color:CGColor(gray:dock ? 1 : 0,alpha:1))
    let bitmap = NSBitmapImageRep(cgImage:c.makeImage()!)
    try bitmap.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:path))
}
for size in [16,32,128,256,512] {
    for factor in [1,2] {
        let suffix = factor == 2 ? "@2x" : ""
        try render(size*factor,dock:true,path:"build/AppIcon.iconset/icon_\(size)x\(size)\(suffix).png")
    }
}
try render(18,dock:false,path:"build/MenuTemplate.png")
try render(36,dock:false,path:"build/MenuTemplate@2x.png")
