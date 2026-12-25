
static void lce_renderFaceDown(FaceCtx& fc, float x, float y, float z, int tex, int flip) {
    const float sx0 = fc.sx0, sx1 = fc.sx1, sy0 = fc.sy0, sz0 = fc.sz0, sz1 = fc.sz1;
    auto vtx = [&](float a, float b, float c, float u, float v) { fc.vertex(a, b, c, u, v); };

	float u00 = U(tex, sx0 * 16.0f);
	float u11 = U(tex, sx1 * 16.0f);
	float v00 = V(tex, sz0 * 16.0f);
	float v11 = V(tex, sz1 * 16.0f);
	if ( sx0 < 0 || sx1 > 1 )
	{
		u00 = U(tex, 0);
		u11 = U(tex, 16);
	}
	if ( sz0 < 0 || sz1 > 1 )
	{
		v00 = V(tex, 0);
		v11 = V(tex, 16);
	}
	float		u01 = u11, u10 = u00, v01 = v00, v10 = v11;
	if ( flip == FLIP_CCW )
	{
		u00 = U(tex, sz0 * 16.0f);
		v00 = V(tex, 16 - sx1 * 16.0f);
		u11 = U(tex, sz1 * 16.0f);
		v11 = V(tex, 16 - sx0 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u01 = u00;
		u10 = u11;
		v00 = v11;
		v11 = v01;
	}
	else if ( flip == FLIP_CW )
	{

		u00 = U(tex, 16 - sz1 * 16.0f);
		v00 = V(tex, sx0 * 16.0f);
		u11 = U(tex, 16 - sz0 * 16.0f);
		v11 = V(tex, sx1 * 16.0f);

		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u00 = u01;
		u11 = u10;
		v01 = v11;
		v10 = v00;
	}
	else if ( flip == FLIP_180 )
	{
		u00 = U(tex, 16 - sx0 * 16.0f);
		u11 = U(tex, 16 - sx1 * 16.0f);
		v00 = V(tex, 16 - sz0 * 16.0f);
		v11 = V(tex, 16 - sz1 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
	}
	float x0 = x + sx0;
	float x1 = x + sx1;
	float y0 = y + sy0;
	float z0 = z + sz0;
	float z1 = z + sz1;
	{
		vtx( ( float )( x0 ), ( float )( y0 ), ( float )( z1 ), ( float )( u10 ), ( float )( v10 ) );
		vtx( ( float )( x0 ), ( float )( y0 ), ( float )( z0 ), ( float )( u00 ), ( float )( v00 ) );
		vtx( ( float )( x1 ), ( float )( y0 ), ( float )( z0 ), ( float )( u01 ), ( float )( v01 ) );
		vtx( ( float )( x1 ), ( float )( y0 ), ( float )( z1 ), ( float )( u11 ), ( float )( v11 ) );
	}
}

static void lce_renderFaceUp(FaceCtx& fc, float x, float y, float z, int tex, int flip) {
    const float sx0 = fc.sx0, sx1 = fc.sx1, sy1 = fc.sy1, sz0 = fc.sz0, sz1 = fc.sz1;
    auto vtx = [&](float a, float b, float c, float u, float v) { fc.vertex(a, b, c, u, v); };

	float u00 = U(tex, sx0 * 16.0f);
	float u11 = U(tex, sx1 * 16.0f);
	float v00 = V(tex, sz0 * 16.0f);
	float v11 = V(tex, sz1 * 16.0f);
	if ( sx0 < 0 || sx1 > 1 )
	{
		u00 = U(tex, 0);
		u11 = U(tex, 16);
	}
	if ( sz0 < 0 || sz1 > 1 )
	{
		v00 = V(tex, 0);
		v11 = V(tex, 16);
	}
	float u01 = u11, u10 = u00, v01 = v00, v10 = v11;
	if ( flip == FLIP_CW )
	{
		u00 = U(tex, sz0 * 16.0f);
		v00 = V(tex, 16 - sx1 * 16.0f);
		u11 = U(tex, sz1 * 16.0f);
		v11 = V(tex, 16 - sx0 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u01 = u00;
		u10 = u11;
		v00 = v11;
		v11 = v01;
	}
	else if ( flip == FLIP_CCW )
	{

		u00 = U(tex, 16 - sz1 * 16.0f);
		v00 = V(tex, sx0 * 16.0f);
		u11 = U(tex, 16 - sz0 * 16.0f);
		v11 = V(tex, sx1 * 16.0f);

		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u00 = u01;
		u11 = u10;
		v01 = v11;
		v10 = v00;
	}
	else if ( flip == FLIP_180 )
	{
		u00 = U(tex, 16 - sx0 * 16.0f);
		u11 = U(tex, 16 - sx1 * 16.0f);
		v00 = V(tex, 16 - sz0 * 16.0f);
		v11 = V(tex, 16 - sz1 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
	}
	float x0 = x + sx0;
	float x1 = x + sx1;
	float y1 = y + sy1;
	float z0 = z + sz0;
	float z1 = z + sz1;
	{
		vtx( ( float )( x1 ), ( float )( y1 ), ( float )( z1 ), ( float )( u11 ), ( float )( v11 ) );
		vtx( ( float )( x1 ), ( float )( y1 ), ( float )( z0 ), ( float )( u01 ), ( float )( v01 ) );
		vtx( ( float )( x0 ), ( float )( y1 ), ( float )( z0 ), ( float )( u00 ), ( float )( v00 ) );
		vtx( ( float )( x0 ), ( float )( y1 ), ( float )( z1 ), ( float )( u10 ), ( float )( v10 ) );
	}
}

static void lce_renderNorth(FaceCtx& fc, float x, float y, float z, int tex, int flip) {
    const float sx0 = fc.sx0, sx1 = fc.sx1, sy0 = fc.sy0, sy1 = fc.sy1, sz0 = fc.sz0;
    auto vtx = [&](float a, float b, float c, float u, float v) { fc.vertex(a, b, c, u, v); };

	float u00 = U(tex, sx0 * 16.0f);
	float u11 = U(tex, sx1 * 16.0f);
	float v00 = V(tex, 16 - sy1 * 16.0f);
	float v11 = V(tex, 16 - sy0 * 16.0f);
	if ( false )
	{
		float tmp = u00;
		u00 = u11;
		u11 = tmp;
	}
	if ( sx0 < 0 || sx1 > 1 )
	{
		u00 = U(tex, 0);
		u11 = U(tex, 16);
	}
	if ( sy0 < 0 || sy1 > 1 )
	{
		v00 = V(tex, 0);
		v11 = V(tex, 16);
	}
	float		u01 = u11, u10 = u00, v01 = v00, v10 = v11;
	if ( flip == FLIP_CCW )
	{
		u00 = U(tex, sy0 * 16.0f);
		v00 = V(tex, 16 - sx0 * 16.0f);
		u11 = U(tex, sy1 * 16.0f);
		v11 = V(tex, 16 - sx1 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u01 = u00;
		u10 = u11;
		v00 = v11;
		v11 = v01;
	}
	else if ( flip == FLIP_CW )
	{

		u00 = U(tex, 16 - sy1 * 16.0f);
		v00 = V(tex, sx1 * 16.0f);
		u11 = U(tex, 16 - sy0 * 16.0f);
		v11 = V(tex, sx0 * 16.0f);

		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u00 = u01;
		u11 = u10;
		v01 = v11;
		v10 = v00;
	}
	else if ( flip == FLIP_180 )
	{
		u00 = U(tex, 16 - sx0 * 16.0f);
		u11 = U(tex, 16 - sx1 * 16.0f);
		v00 = V(tex, sy1 * 16.0f);
		v11 = V(tex, sy0 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
	}
	float x0 = x + sx0;
	float x1 = x + sx1;
	float y0 = y + sy0;
	float y1 = y + sy1;
	float z0 = z + sz0;
	{
		vtx( ( float )( x0 ), ( float )( y1 ), ( float )( z0 ), ( float )( u01 ), ( float )( v01 ) );
		vtx( ( float )( x1 ), ( float )( y1 ), ( float )( z0 ), ( float )( u00 ), ( float )( v00 ) );
		vtx( ( float )( x1 ), ( float )( y0 ), ( float )( z0 ), ( float )( u10 ), ( float )( v10 ) );
		vtx( ( float )( x0 ), ( float )( y0 ), ( float )( z0 ), ( float )( u11 ), ( float )( v11 ) );
	}
}

static void lce_renderSouth(FaceCtx& fc, float x, float y, float z, int tex, int flip) {
    const float sx0 = fc.sx0, sx1 = fc.sx1, sy0 = fc.sy0, sy1 = fc.sy1, sz1 = fc.sz1;
    auto vtx = [&](float a, float b, float c, float u, float v) { fc.vertex(a, b, c, u, v); };

	float u00 = U(tex, sx0 * 16.0f);
	float u11 = U(tex, sx1 * 16.0f);
	float v00 = V(tex, 16 - sy1 * 16.0f);
	float v11 = V(tex, 16 - sy0 * 16.0f);
	if ( false )
	{
		float tmp = u00;
		u00 = u11;
		u11 = tmp;
	}
	if ( sx0 < 0 || sx1 > 1 )
	{
		u00 = U(tex, 0);
		u11 = U(tex, 16);
	}
	if ( sy0 < 0 || sy1 > 1 )
	{
		v00 = V(tex, 0);
		v11 = V(tex, 16);
	}
	float		u01 = u11, u10 = u00, v01 = v00, v10 = v11;
	if ( flip == FLIP_CW )
	{
		u00 = U(tex, sy0 * 16.0f);
		v11 = V(tex, 16 - sx0 * 16.0f);
		u11 = U(tex, sy1 * 16.0f);
		v00 = V(tex, 16 - sx1 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u01 = u00;
		u10 = u11;
		v00 = v11;
		v11 = v01;
	}
	else if ( flip == FLIP_CCW )
	{

		u00 = U(tex, 16 - sy1 * 16.0f);
		v00 = V(tex, sx0 * 16.0f);
		u11 = U(tex, 16 - sy0 * 16.0f);
		v11 = V(tex, sx1 * 16.0f);

		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u00 = u01;
		u11 = u10;
		v01 = v11;
		v10 = v00;
	}
	else if ( flip == FLIP_180 )
	{
		u00 = U(tex, 16 - sx0 * 16.0f);
		u11 = U(tex, 16 - sx1 * 16.0f);
		v00 = V(tex, sy1 * 16.0f);
		v11 = V(tex, sy0 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
	}
	float x0 = x + sx0;
	float x1 = x + sx1;
	float y0 = y + sy0;
	float y1 = y + sy1;
	float z1 = z + sz1;
	{
		vtx( ( float )( x0 ), ( float )( y1 ), ( float )( z1 ), ( float )( u00 ), ( float )( v00 ) );
		vtx( ( float )( x0 ), ( float )( y0 ), ( float )( z1 ), ( float )( u10 ), ( float )( v10 ) );
		vtx( ( float )( x1 ), ( float )( y0 ), ( float )( z1 ), ( float )( u11 ), ( float )( v11 ) );
		vtx( ( float )( x1 ), ( float )( y1 ), ( float )( z1 ), ( float )( u01 ), ( float )( v01 ) );
	}
}

static void lce_renderWest(FaceCtx& fc, float x, float y, float z, int tex, int flip) {
    const float sx0 = fc.sx0, sy0 = fc.sy0, sy1 = fc.sy1, sz0 = fc.sz0, sz1 = fc.sz1;
    auto vtx = [&](float a, float b, float c, float u, float v) { fc.vertex(a, b, c, u, v); };

	float u00 = U(tex, sz0 * 16.0f);
	float u11 = U(tex, sz1 * 16.0f);
	float v00 = V(tex, 16 - sy1 * 16.0f);
	float v11 = V(tex, 16 - sy0 * 16.0f);
	if ( false )
	{
		float tmp = u00;
		u00 = u11;
		u11 = tmp;
	}
	if ( sz0 < 0 || sz1 > 1 )
	{
		u00 = U(tex, 0);
		u11 = U(tex, 16);
	}
	if ( sy0 < 0 || sy1 > 1 )
	{
		v00 = V(tex, 0);
		v11 = V(tex, 16);
	}
	float		u01 = u11, u10 = u00, v01 = v00, v10 = v11;
	if ( flip == FLIP_CW )
	{
		u00 = U(tex, sy0 * 16.0f);
		v00 = V(tex, 16 - sz1 * 16.0f);
		u11 = U(tex, sy1 * 16.0f);
		v11 = V(tex, 16 - sz0 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u01 = u00;
		u10 = u11;
		v00 = v11;
		v11 = v01;
	}
	else if ( flip == FLIP_CCW )
	{

		u00 = U(tex, 16 - sy1 * 16.0f);
		v00 = V(tex, sz0 * 16.0f);
		u11 = U(tex, 16 - sy0 * 16.0f);
		v11 = V(tex, sz1 * 16.0f);

		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u00 = u01;
		u11 = u10;
		v01 = v11;
		v10 = v00;
	}
	else if ( flip == FLIP_180 )
	{
		u00 = U(tex, 16 - sz0 * 16.0f);
		u11 = U(tex, 16 - sz1 * 16.0f);
		v00 = V(tex, sy1 * 16.0f);
		v11 = V(tex, sy0 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
	}
	float x0 = x + sx0;
	float y0 = y + sy0;
	float y1 = y + sy1;
	float z0 = z + sz0;
	float z1 = z + sz1;
	{
		vtx( ( float )( x0 ), ( float )( y1 ), ( float )( z1 ), ( float )( u01 ), ( float )( v01 ) );
		vtx( ( float )( x0 ), ( float )( y1 ), ( float )( z0 ), ( float )( u00 ), ( float )( v00 ) );
		vtx( ( float )( x0 ), ( float )( y0 ), ( float )( z0 ), ( float )( u10 ), ( float )( v10 ) );
		vtx( ( float )( x0 ), ( float )( y0 ), ( float )( z1 ), ( float )( u11 ), ( float )( v11 ) );
	}
}

static void lce_renderEast(FaceCtx& fc, float x, float y, float z, int tex, int flip) {
    const float sx1 = fc.sx1, sy0 = fc.sy0, sy1 = fc.sy1, sz0 = fc.sz0, sz1 = fc.sz1;
    auto vtx = [&](float a, float b, float c, float u, float v) { fc.vertex(a, b, c, u, v); };

	float u00 = U(tex, sz0 * 16.0f);
	float u11 = U(tex, sz1 * 16.0f);
	float v00 = V(tex, 16 - sy1 * 16.0f);
	float v11 = V(tex, 16 - sy0 * 16.0f);
	if ( false )
	{
		float tmp = u00;
		u00 = u11;
		u11 = tmp;
	}
	if ( sz0 < 0 || sz1 > 1 )
	{
		u00 = U(tex, 0);
		u11 = U(tex, 16);
	}
	if ( sy0 < 0 || sy1 > 1 )
	{
		v00 = V(tex, 0);
		v11 = V(tex, 16);
	}
	float		u01 = u11, u10 = u00, v01 = v00, v10 = v11;
	if ( flip == FLIP_CCW )
	{
		u00 = U(tex, sy0 * 16.0f);
		v00 = V(tex, 16 - sz0 * 16.0f);
		u11 = U(tex, sy1 * 16.0f);
		v11 = V(tex, 16 - sz1 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u01 = u00;
		u10 = u11;
		v00 = v11;
		v11 = v01;
	}
	else if ( flip == FLIP_CW )
	{

		u00 = U(tex, 16 - sy1 * 16.0f);
		v00 = V(tex, sz1 * 16.0f);
		u11 = U(tex, 16 - sy0 * 16.0f);
		v11 = V(tex, sz0 * 16.0f);

		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
		u00 = u01;
		u11 = u10;
		v01 = v11;
		v10 = v00;
	}
	else if ( flip == FLIP_180 )
	{
		u00 = U(tex, 16 - sz0 * 16.0f);
		u11 = U(tex, 16 - sz1 * 16.0f);
		v00 = V(tex, sy1 * 16.0f);
		v11 = V(tex, sy0 * 16.0f);
		u01 = u11;
		u10 = u00;
		v01 = v00;
		v10 = v11;
	}
	float x1 = x + sx1;
	float y0 = y + sy0;
	float y1 = y + sy1;
	float z0 = z + sz0;
	float z1 = z + sz1;
	{
		vtx( ( float )( x1 ), ( float )( y0 ), ( float )( z1 ), ( float )( u10 ), ( float )( v10 ) );
		vtx( ( float )( x1 ), ( float )( y0 ), ( float )( z0 ), ( float )( u11 ), ( float )( v11 ) );
		vtx( ( float )( x1 ), ( float )( y1 ), ( float )( z0 ), ( float )( u01 ), ( float )( v01 ) );
		vtx( ( float )( x1 ), ( float )( y1 ), ( float )( z1 ), ( float )( u00 ), ( float )( v00 ) );
	}
}
