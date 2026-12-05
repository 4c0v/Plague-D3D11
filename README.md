My again little port from OpenGL to DirectX11 2.0 but for Black Plague 


Game doesn't look much different unlike Overture since I can only translates the game lighting via shim and I tried to rewrite the game own light shaders but that still didn't give much of a difference so I call it quits from here

`Water`
  ![Water](screenshots/Final2.0.png)
  
  `Start`
  ![Start](screenshots/Final.png)

Fixed bloom and finally it looks a little better
shim creating a D3D11 device on my RTX 3070 at feature level 11_0 and a 1920x1080 swap chain, the game still thinks it's talking to OpenGL but every draw goes through D3D11

`[d3d] adapter: NVIDIA GeForce RTX 3070`
`feature level 0xb000, 10x10,`
`[d3d] swap chain (re)created for window 000A0946, 1920x1080`

`D3D11`

  ![Bloom](screenshots/Bloom.png)

So far the real textures and lighting now show up only bloom is still for some reason?
The game seems to be picking its "Fallback01" no shader lighting path 
It is the same renderer design as Overture, each frame does a depth-only pass then occlusion queries then for each light a stencil shadow pass followed by an additive lighting pass

`D3D11 TEST`

  ![TEST](screenshots/Test.png)

Shim now renders 3D geometry but textures are missing so everything is flat and dark

`No shaders`

  ![NS](screenshots/NS.png)

Plague-d3d11 is primarily distributed under the terms of the BSD 2-Clause license. See [LICENSE](LICENSE)
