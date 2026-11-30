// The mobile build of X-Plane compiles the XLua 1 sources with MOBILE=1 and without the generated glue. The
// xlua_mobile_check program links the same sources, so that a change that needs a desktop-only symbol fails in
// the build. It does not run.

int main()
{
	return 0;
}
